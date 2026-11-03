'use strict';

// This bounded source model powers navigation, never compilation or execution.
// Keep uncertain dynamic values unresolved rather than searching by spelling.
const { documentationBefore, documentationBlocks, parseDocumentation, splitTopLevel, typeEnd } = require('./emmy');

const KEYWORDS = new Set(('and break do else elseif end false for function goto if in local nil not or repeat return then true until while global record interface enum type is as userdata metamethod').split(' '));
const CONTINUATION = new Set(['.', ':', '(', '[', '{', '+', '-', '*', '/', '//', '%', '^', '..', 'and', 'or', '|', '&', '~', '<<', '>>', '==', '~=', '<', '>', '<=', '>=']);

function lex(text) {
    const tokens = [];
    let offset = 0, line = 0;
    const advance = end => {
        for (let i = offset; i < end; i++) if (text[i] === '\n') line++;
        offset = end;
    };
    while (offset < text.length) {
        const start = offset, startLine = line, value = text[offset];
        if (/\s/.test(value)) { advance(offset + 1); continue; }
        const comment = text.startsWith('--', offset);
        const content = offset + (comment ? 2 : 0);
        const long = /^\[(=*)\[/.exec(text.slice(content));
        if (long) {
            const close = ']' + long[1] + ']';
            const found = text.indexOf(close, content + long[0].length);
            const end = found < 0 ? text.length : found + close.length;
            if (!comment) tokens.push({ kind: 'string', text: text.slice(start, end), value: text.slice(content + long[0].length, found < 0 ? end : found), start, end, line: startLine, long: true });
            advance(end); continue;
        }
        if (comment) {
            const end = text.indexOf('\n', offset);
            advance(end < 0 ? text.length : end); continue;
        }
        if (value === '"' || value === "'") {
            let end = offset + 1;
            while (end < text.length && text[end] !== value && text[end] !== '\n' && text[end] !== '\r') {
                if (text[end] === '\\') end += 2;
                else end++;
            }
            const closed = text[end] === value;
            if (closed) end++;
            end = Math.min(text.length, end);
            const raw = text.slice(start, end);
            // Imports/package owners are deliberately literal. Do not turn an
            // arbitrary Lua escape sequence into a filesystem path.
            const decoded = closed && !raw.includes('\\') ? raw.slice(1, -1) : undefined;
            tokens.push({ kind: 'string', text: raw, value: decoded, start, end, line: startLine, closed });
            advance(end); continue;
        }
        const word = /^[A-Za-z_]\w*/.exec(text.slice(offset));
        if (word) {
            const end = offset + word[0].length;
            tokens.push({ kind: KEYWORDS.has(word[0]) ? 'keyword' : 'identifier', text: word[0], value: word[0], start, end, line });
            advance(end); continue;
        }
        const number = /^(?:0[xX][0-9a-fA-F]+(?:\.[0-9a-fA-F]*)?(?:[pP][+-]?\d+)?|\d+(?:\.(?!\.)\d*)?(?:[eE][+-]?\d+)?)/.exec(text.slice(offset));
        if (number) {
            tokens.push({ kind: 'number', text: number[0], value: number[0], start, end: start + number[0].length, line });
            advance(start + number[0].length); continue;
        }
        const punctuation = /^(?:\.\.\.|\.\.|==|~=|<=|>=|::|<<|>>|\/\/|[\s\S])/.exec(text.slice(offset))[0];
        tokens.push({ kind: 'punctuation', text: punctuation, value: punctuation, start, end: start + punctuation.length, line });
        advance(start + punctuation.length);
    }
    return tokens;
}

function packageInfo(text) {
    // Match the compiler's metadata subset, including its comment restrictions.
    if (/--\[/.test(text)) return undefined;
    const tokens = lex(text);
    let i = 0;
    const take = value => tokens[i]?.value === value ? tokens[i++] : undefined;
    if (!take('return') || !take('{')) return undefined;
    let owner, isPublic = false;
    while (tokens[i] && tokens[i].value !== '}') {
        const field = tokens[i++];
        if (field.kind !== 'identifier' || !take('=')) return undefined;
        if (field.value === 'module' && owner === undefined) {
            const value = tokens[i++];
            if (value?.kind !== 'string' || value.long || !value.closed || typeof value.value !== 'string' ||
                !value.value || Buffer.byteLength(value.value, 'utf8') >= 256 || /[\x00-\x20\\#/]/.test(value.value)) return undefined;
            owner = value.value;
        } else if (field.value === 'public' && !isPublic && take('true')) isPublic = true;
        else return undefined;
        if (tokens[i]?.value === '}') break;
        if (!take(',') && !take(';')) return undefined;
    }
    if (!take('}')) return undefined;
    take(';');
    if (i !== tokens.length || (owner !== undefined) === isPublic) return undefined;
    return { owner, module: owner, public: isPublic };
}

function analyze(text, file = '') {
    const tokens = lex(text), symbols = [], imports = [], scopes = [];
    let index = 0, nextScope = 0, exported, tableDepth = 0;
    const annotationReferences = [];
    const root = createScope(undefined, 0, 'file');
    root.end = text.length;
    const eof = () => index >= tokens.length;
    const at = (value, shift = 0) => tokens[index + shift]?.value === value;
    const take = value => at(value) ? tokens[index++] : undefined;
    const tokenEnd = () => tokens[Math.max(0, index - 1)]?.end || 0;
    const isName = token => token?.kind === 'identifier' || token?.value === 'self';
    const lineBoundary = previous => previous && tokens[index] && tokens[index].line > previous.line;

    function createScope(parent, start, kind = 'block') {
        if (parent && parent.depth >= 128) throw new RangeError('WS navigation source nesting exceeds 128 levels');
        const scope = { id: nextScope++, parent, start, end: text.length, kind, symbols: [], bindings: new Map(), depth: parent ? parent.depth + 1 : 0 };
        scopes.push(scope); return scope;
    }
    function docAt(start) { return documentationBefore(text, start); }
    function symbol(name, kind, token, scope, options = {}) {
        const value = { id: `${file}#${token.start}:${name}`, name, kind, file, start: token.start, end: token.end,
            rangeStart: options.rangeStart ?? token.start, rangeEnd: options.rangeEnd ?? token.end,
            scope, visibleFrom: token.end, members: Object.create(null), parameters: [], returns: [], ...options };
        symbols.push(value);
        if (!options.memberOnly) {
            scope.symbols.push(value);
            const bindings = scope.bindings.get(name) || [];
            bindings.push(value); scope.bindings.set(name, bindings);
        }
        if (options.owner) {
            const previous = options.owner.members[name];
            if (previous) {
                previous.memberWrites = previous.memberWrites || [];
                previous.memberWrites.push({ at: token.start, scope, value });
            } else options.owner.members[name] = value;
            value.parentId = options.owner.id;
        }
        token.declaration = value;
        return value;
    }
    function lookup(name, offset, scope = scopeAt(offset)) {
        for (let current = scope; current; current = current.parent) {
            const matches = current.bindings.get(name) || [];
            for (let i = matches.length - 1; i >= 0; i--) if (matches[i].visibleFrom <= offset) return matches[i];
        }
        return undefined;
    }
    function scopeAt(offset) {
        let found = root;
        for (const scope of scopes) if (scope.start <= offset && offset <= scope.end && scope.depth > found.depth) found = scope;
        return found;
    }
    function closeScope(scope, end) { scope.end = end; }
    function balanced(open, close) {
        if (!take(open)) return;
        let depth = 1;
        while (!eof() && depth) {
            if (at(open)) depth++;
            if (at(close)) depth--;
            index++;
        }
    }
    function typeText(stops = new Set(['=', ',', ';', ')']), stopAtNewline = true, recordField = false) {
        const startIndex = index;
        const stack = [];
        let previous;
        while (!eof()) {
            const token = tokens[index], value = token.value;
            if (!stack.length && (stops.has(value) || value === 'end' || value === 'else' || value === 'elseif' ||
                (stopAtNewline && lineBoundary(previous)) ||
                (recordField && index > startIndex && isName(token) && tokens[index + 1]?.value === ':'))) break;
            if (['(', '{', '[', '<'].includes(value)) stack.push({ '(': ')', '{': '}', '[': ']', '<': '>' }[value]);
            else if (stack[stack.length - 1] === value) stack.pop();
            else if (!stack.length && [')', '}', ']'].includes(value)) break;
            previous = token; index++;
        }
        return { text: index > startIndex ? text.slice(tokens[startIndex].start, tokens[index - 1].end).trim() : '', tokens: tokens.slice(startIndex, index) };
    }
    function applyDocumentation(value, doc) {
        if (!doc) return;
        value.doc = doc;
        if (!value.type && doc.type) value.type = doc.type;
        if (doc.class) {
            value.type = value.type || doc.class.name;
            const declaration = { start: doc.class.start ?? value.start, end: doc.class.end ?? value.end };
            const classValue = value.name === doc.class.name && ['record', 'interface'].includes(value.kind) ? value :
                symbol(doc.class.name, 'record', declaration, value.scope, { visibleFrom: 0, rangeStart: doc.start, rangeEnd: value.rangeEnd, doc, memberOnly: false, annotation: true });
            value.annotationClass = classValue;
            classValue.members = value.members;
            for (const field of doc.fields || []) {
                if (value.members[field.name]) {
                    const member = value.members[field.name];
                    member.doc = member.doc || { description: field.description, summary: field.description };
                    continue;
                }
                const fieldValue = symbol(field.name, /^fun(?:ction)?\b/.test(field.type) ? 'function' : 'field',
                    { start: field.start ?? value.start, end: field.end ?? value.end }, value.scope,
                    { owner: classValue, memberOnly: true, type: field.type, doc: { description: field.description, summary: field.description }, annotation: true });
                fieldValue.signature = `${field.name}: ${field.type}`;
                functionType(fieldValue);
                value.members[field.name] = fieldValue;
            }
        }
        if (value.parameters.length) for (const parameter of value.parameters) {
            const annotated = (doc.params || []).find(item => item.name === parameter.name);
            if (annotated) {
                parameter.type = parameter.type || annotated.type;
                if (parameter.symbol) parameter.symbol.type = parameter.type;
                parameter.description = annotated.description;
                parameter.optional = annotated.optional;
            }
        }
        if (!value.returns.length) value.returns = doc.returns || [];
    }
    function functionType(value) {
        const match = /^(?:fun|function)(?:<[^>]*>)?\s*\(/.exec(value.type || '');
        if (!match) return;
        let depth = 1, end = match[0].length;
        for (; end < value.type.length && depth; end++) {
            if (value.type[end] === '(') depth++;
            else if (value.type[end] === ')') depth--;
        }
        if (depth) return;
        value.parameters = splitTopLevel(value.type.slice(match[0].length, end - 1)).map((entry, i) => {
            const named = /^(\.\.\.|[A-Za-z_]\w*)\s*:\s*([\s\S]*)$/.exec(entry);
            return named ? { name: named[1], type: named[2] } : { name: `arg${i + 1}`, type: entry };
        });
        const result = value.type.slice(end).trim();
        if (result.startsWith(':')) value.returns = splitTopLevel(result.slice(1)).map(type => ({ type }));
    }
    function attach(value, result, offset) {
        if (!value || !result) return;
        value.value = result;
        if (result.imported) { value.imported = result.imported; value.typeOnly = result.typeOnly || value.typeOnly; }
        if (result.table) {
            value.members = result.table.members;
            for (const member of Object.values(value.members)) { member.owner = value; member.parentId = value.id; }
        }
        if (result.function) {
            const fn = result.function;
            value.kind = 'function'; value.parameters = fn.parameters; value.returns = fn.returns;
            value.signature = `${value.name}${fn.signature?.slice(fn.signature.indexOf('(')) || '()'}`;
            value.rangeEnd = fn.rangeEnd;
            value.bodyScope = fn.bodyScope;
        }
        if (result.refName) {
            const target = resolveReference(result, offset);
            if (target?.kind === 'function') {
                value.kind = 'function'; value.parameters = target.parameters; value.returns = target.returns;
                value.signature = `${value.name}${target.signature?.slice(target.signature.indexOf('(')) || '()'}`;
            }
        }
    }
    function parameterList(scope, owner, typeOnly = false) {
        const parameters = [];
        if (!take('(')) return parameters;
        while (!eof() && !at(')')) {
            const startIndex = index;
            if (isName(tokens[index]) || at('...')) {
                const token = tokens[index++];
                let name = token.value, type;
                if (take(':')) type = typeText(new Set([',', ')']), false).text;
                else if (typeOnly) { type = name; name = `arg${parameters.length + 1}`; }
                const parameter = { name, type, start: token.start, end: token.end };
                if (!typeOnly && name !== '...') parameter.symbol = symbol(name, 'parameter', token, scope, { type, ownerFunction: owner, visibleFrom: scope.start, memberOnly: false });
                parameters.push(parameter);
            } else typeText(new Set([',', ')']), false);
            if (!take(',')) {
                if (index === startIndex) index++;
                if (!at(')')) {
                    while (!eof() && !at(',') && !at(')')) index++;
                    take(',');
                }
            }
        }
        take(')'); return parameters;
    }
    function functionBody(value, scope, functionToken, methodOwner) {
        const signatureStart = tokens[index]?.start ?? functionToken.end;
        if (at('<')) balanced('<', '>');
        const functionScope = createScope(scope, functionToken.start, 'function');
        const parameters = parameterList(functionScope, value);
        let returns = [];
        if (take(':')) {
            const result = typeText(new Set([';', 'return', 'local', 'global', 'if', 'for', 'while', 'repeat']), true);
            returns = result.text ? [{ type: result.text }] : [];
        }
        const headerEnd = tokens[index - 1]?.end || functionToken.end;
        if (value) {
            value.parameters = parameters; value.returns = returns;
            value.signature = `${value.name}${text.slice(signatureStart, headerEnd).trim()}`;
            value.bodyScope = functionScope;
        }
        if (methodOwner) {
            const implicit = { start: functionToken.start, end: functionToken.start };
            symbol('self', 'parameter', implicit, functionScope, { type: methodOwner.name, ownerSymbol: methodOwner, visibleFrom: functionScope.start, implicit: true });
        }
        parseBlock(functionScope, new Set(['end']));
        const end = take('end')?.end ?? tokenEnd();
        closeScope(functionScope, end);
        if (value) { value.rangeEnd = end; applyDocumentation(value, value.doc); }
        return { parameters, returns, signature: value?.signature || text.slice(signatureStart, headerEnd).trim(), rangeEnd: end, bodyScope: functionScope };
    }
    function importedAt(scope) {
        const first = tokens[index];
        if (!take('require')) return undefined;
        const parentheses = !!take('(');
        const token = tokens[index];
        if (token?.kind !== 'string' || token.long || typeof token.value !== 'string') return undefined;
        index++;
        if (parentheses) take(')');
        if (!/^[A-Za-z_]\w*(?:\.[A-Za-z_]\w*)*$/.test(token.value)) return undefined;
        const result = { imported: token.value, start: token.start + 1, end: token.end - 1, importStart: first.start,
            importEnd: tokenEnd(), scope, token };
        token.import = result; imports.push(result); return result;
    }
    function tableExpression(scope) {
        if (++tableDepth > 128) throw new RangeError('WS navigation table nesting exceeds 128 levels');
        const opening = tokens[index++];
        const table = { id: `${file}#${opening.start}:table`, name: '', kind: 'table', file,
            start: opening.start, end: opening.end, rangeStart: opening.start, rangeEnd: opening.end, members: Object.create(null), scope };
        while (!eof() && !at('}')) {
            const before = index;
            let key;
            if (isName(tokens[index]) && at('=', 1)) { key = tokens[index++]; index++; }
            else if (at('[') && tokens[index + 1]?.kind === 'string' && at(']', 2) && at('=', 3)) {
                index++; key = tokens[index++]; index += 2;
            }
            const value = expression(scope, new Set([',', ';', '}']), true);
            if (key && typeof key.value === 'string') {
                const member = symbol(key.value, 'field', key, scope, { owner: table, memberOnly: true, visibleFrom: 0,
                    rangeStart: key.start, rangeEnd: tokenEnd(), doc: docAt(key.start) });
                attach(member, value, key.start);
                applyDocumentation(member, member.doc);
            }
            if (!take(',') && !take(';') && index === before) index++;
        }
        table.rangeEnd = take('}')?.end ?? tokenEnd();
        tableDepth--;
        return { table };
    }
    function expression(scope, stops = new Set([',', ';']), stopAtNewline = true) {
        const startIndex = index;
        let candidate, previous;
        const stack = [];
        while (!eof()) {
            const token = tokens[index], value = token.value;
            const continuedLine = CONTINUATION.has(value) || CONTINUATION.has(previous?.value) || token.kind === 'string';
            if (!stack.length && (stops.has(value) || ['end', 'else', 'elseif', 'until'].includes(value) ||
                (stopAtNewline && lineBoundary(previous) && !continuedLine))) break;
            if (value === 'function') {
                index++;
                const fn = functionBody(undefined, scope, token);
                if (index > startIndex) candidate = candidate || { function: fn };
                previous = tokens[index - 1]; continue;
            }
            if (value === '{') {
                const table = tableExpression(scope);
                if (index > startIndex && !candidate) candidate = table;
                previous = tokens[index - 1]; continue;
            }
            if (value === 'require') {
                const result = importedAt(scope);
                if (result && !candidate) candidate = result;
                previous = tokens[index - 1] || token; continue;
            }
            if (index === startIndex && isName(token)) {
                const parts = [];
                let j = index + 1;
                while (['.', ':'].includes(tokens[j]?.value) && isName(tokens[j + 1])) { parts.push(tokens[j + 1].value); j += 2; }
                candidate = { refName: token.value, parts, refOffset: token.start, scope };
            }
            if (['(', '['].includes(value)) stack.push(value === '(' ? ')' : ']');
            else if (stack[stack.length - 1] === value) stack.pop();
            else if (!stack.length && [')', ']'].includes(value)) break;
            previous = token; index++;
        }
        // A reference used as a callee/operand is its result, not a function
        // alias. Retain only an entire literal/anonymous function/bare chain.
        if (candidate?.refName) {
            const expected = 1 + (candidate.parts || []).length * 2;
            if (index - startIndex !== expected) return { unknown: true };
        } else if (candidate?.imported) {
            const end = tokens[index - 1]?.end ?? candidate.importEnd;
            if (candidate.importStart !== tokens[startIndex]?.start || end !== candidate.importEnd) return { unknown: true };
        } else if (candidate?.table) {
            if (candidate.table.rangeStart !== tokens[startIndex]?.start || candidate.table.rangeEnd !== tokens[index - 1]?.end) return { unknown: true };
        } else if (candidate?.function && candidate.function.rangeEnd !== tokens[index - 1]?.end) return { unknown: true };
        return candidate;
    }
    function localDeclaration(scope, prefix) {
        const declarationStart = prefix.start;
        if (at('function')) { parseFunctionDeclaration(scope, prefix.value !== 'global', declarationStart); return; }
        if (at('record') || at('interface') || at('enum')) { parseRecord(prefix.value === 'global' ? root : scope, declarationStart); return; }
        if (at('type')) { parseTypeAlias(prefix.value === 'global' ? root : scope, declarationStart); return; }
        const declarations = [];
        while (isName(tokens[index])) {
            const token = tokens[index++];
            if (at('<')) balanced('<', '>');
            const type = take(':') ? typeText().text : undefined;
            const value = symbol(token.value, 'variable', token, prefix.value === 'global' ? root : scope,
                { type, rangeStart: declarationStart, doc: docAt(declarationStart), visibleFrom: Infinity, global: prefix.value === 'global' });
            declarations.push(value);
            if (!take(',')) break;
        }
        const values = [];
        if (take('=')) {
            do { values.push(expression(scope)); } while (take(','));
        }
        const end = tokenEnd();
        for (let i = 0; i < declarations.length; i++) {
            const value = declarations[i];
            value.visibleFrom = value.global ? 0 : end;
            value.rangeEnd = end;
            attach(value, values[i], value.start);
            if (values[i]?.imported) { values[i].alias = value.name; values[i].symbol = value; }
            applyDocumentation(value, value.doc);
        }
    }
    function parseTypeAlias(scope, declarationStart) {
        const opening = tokens[index++];
        if (!isName(tokens[index])) return;
        const token = tokens[index++];
        if (at('<')) balanced('<', '>');
        const result = take('=') ? expression(scope) : undefined;
        const end = tokenEnd();
        const value = symbol(token.value, 'type', token, scope, { rangeStart: declarationStart ?? opening.start, rangeEnd: end,
            typeOnly: true, visibleFrom: token.end, doc: docAt(declarationStart ?? opening.start) });
        if (result?.imported) { result.typeOnly = true; result.alias = value.name; result.symbol = value; attach(value, result, token.start); }
        else {
            const eq = tokens.findIndex((item, j) => item.start >= token.end && item.value === '=' && j < index);
            if (eq >= 0 && eq < index - 1) value.type = text.slice(tokens[eq + 1].start, end).trim();
            attach(value, result, token.start);
        }
        applyDocumentation(value, value.doc);
    }
    function parseRecord(scope, declarationStart, owner) {
        const opening = tokens[index++];
        if (!isName(tokens[index])) return;
        const name = tokens[index++];
        const value = symbol(name.value, opening.value, name, scope, { rangeStart: declarationStart ?? opening.start,
            visibleFrom: name.end, owner, memberOnly: false, doc: docAt(declarationStart ?? opening.start) });
        if (at('<')) balanced('<', '>');
        const recordScope = createScope(scope, opening.start, 'record');
        if (take('is')) typeText(new Set([';']), true, true);
        while (!eof() && !at('end')) {
            const before = index;
            if (at('record') || at('interface') || at('enum')) parseRecord(recordScope, undefined, value);
            else if (take('type')) {
                const key = tokens[index];
                if (isName(key)) {
                    index++;
                    if (at('<')) balanced('<', '>');
                    const type = take('=') ? typeText(new Set([';']), true, true).text : '';
                    symbol(key.value, 'type', key, recordScope, { type, owner: value, memberOnly: false, visibleFrom: 0 });
                }
            } else {
                const metamethod = take('metamethod');
                const key = tokens[index];
                if (isName(key) && at(':', 1)) {
                    index += 2;
                    const type = typeText(new Set([';']), true, true);
                    const field = symbol(key.value, /^function\b/.test(type.text) ? 'function' : 'field', key, recordScope,
                        { type: type.text, owner: value, memberOnly: true, visibleFrom: 0,
                            rangeStart: metamethod?.start ?? key.start, rangeEnd: tokenEnd(), doc: docAt(metamethod?.start ?? key.start) });
                    field.signature = `${field.name}: ${type.text}`;
                    if (/^function\b/.test(type.text)) {
                        const saved = index;
                        index = tokens.indexOf(type.tokens[0]) + 1;
                        field.parameters = parameterList(recordScope, field, true);
                        if (take(':')) field.returns = [{ type: text.slice(tokens[index]?.start ?? tokenEnd(), type.tokens.at(-1)?.end ?? tokenEnd()).trim() }];
                        index = saved;
                    }
                    applyDocumentation(field, field.doc);
                } else index++;
            }
            take(';');
            if (before === index) index++;
        }
        value.rangeEnd = take('end')?.end ?? tokenEnd();
        closeScope(recordScope, value.rangeEnd);
        applyDocumentation(value, value.doc);
    }
    function parseFunctionDeclaration(scope, local, declarationStart) {
        const opening = tokens[index++];
        if (!isName(tokens[index])) return;
        const parts = [tokens[index++]];
        let method = false;
        while ((at('.') || at(':')) && isName(tokens[index + 1])) {
            method = at(':'); index++; parts.push(tokens[index++]);
        }
        const name = parts.at(-1);
        let owner;
        if (parts.length > 1) owner = resolveChain(parts[0].value, parts.slice(1, -1).map(p => p.value), name.start, scope);
        if (owner?.imported && !owner.id) owner = undefined;
        const previous = parts.length === 1 && !local ? lookup(name.value, name.start, scope) : undefined;
        const value = previous || symbol(name.value, 'function', name, local ? scope : parts.length > 1 && owner ? scope : root,
            { owner, memberOnly: parts.length > 1, visibleFrom: local ? name.end : 0,
                rangeStart: declarationStart ?? opening.start, doc: docAt(declarationStart ?? opening.start), global: !local && parts.length === 1 });
        if (previous) {
            value.kind = 'function'; value.implementationStart = name.start; value.implementationEnd = name.end;
            value.rangeStart = declarationStart ?? opening.start;
            value.doc = docAt(declarationStart ?? opening.start) || value.doc;
            name.declaration = value;
        }
        value.method = method;
        functionBody(value, scope, opening, method ? owner : undefined);
    }
    function assignment(scope) {
        const start = index, paths = [];
        do {
            if (!isName(tokens[index])) { index = start; return false; }
            const parts = [tokens[index++]];
            while ((at('.') || at(':')) && isName(tokens[index + 1])) { index++; parts.push(tokens[index++]); }
            paths.push(parts);
        } while (take(','));
        if (!take('=')) { index = start; return false; }
        const values = [];
        do { values.push(expression(scope)); } while (take(','));
        const end = tokenEnd();
        for (let i = 0; i < paths.length; i++) {
            const parts = paths[i], key = parts.at(-1), result = values[i];
            if (parts.length === 1) {
                let value = lookup(key.value, key.start, scope);
                if (!value) value = symbol(key.value, 'variable', key, root, { global: true, visibleFrom: 0, rangeEnd: end });
                else {
                    value.writes = value.writes || [];
                    value.writes.push({ at: end, scope, value: result });
                    key.reference = value;
                }
                if (result?.function && value.scope === scope) {
                    const initial = value.value;
                    attach(value, result, key.start);
                    value.value = initial;
                    value.implementationStart = key.start; value.implementationEnd = key.end;
                }
            } else {
                const owner = resolveChain(parts[0].value, parts.slice(1, -1).map(p => p.value), key.start, scope);
                if (owner && !owner.imported) {
                    const value = symbol(key.value, 'field', key, scope, { owner, memberOnly: true, visibleFrom: 0,
                        rangeStart: key.start, rangeEnd: end, doc: docAt(parts[0].start) });
                    attach(value, result, key.start); applyDocumentation(value, value.doc);
                }
            }
        }
        return true;
    }
    function parseIf(scope) {
        index++;
        while (!eof()) {
            expression(scope, new Set(['then']), false);
            const then = take('then');
            if (!then) return;
            const branch = createScope(scope, then.end, 'branch');
            parseBlock(branch, new Set(['elseif', 'else', 'end']));
            closeScope(branch, tokens[index]?.start ?? tokenEnd());
            if (take('elseif')) continue;
            if (take('else')) {
                const last = createScope(scope, tokenEnd(), 'branch');
                parseBlock(last, new Set(['end']));
                closeScope(last, tokens[index]?.start ?? tokenEnd());
            }
            take('end'); return;
        }
    }
    function parseLoop(scope) {
        const opening = tokens[index++];
        if (opening.value === 'repeat') {
            const loop = createScope(scope, opening.end, 'loop');
            parseBlock(loop, new Set(['until']));
            take('until'); expression(loop);
            closeScope(loop, tokenEnd()); return;
        }
        const names = [];
        if (opening.value === 'for') {
            while (isName(tokens[index])) {
                const token = tokens[index++];
                const type = take(':') ? typeText(new Set([',', '=', 'in']), false).text : undefined;
                names.push({ token, type });
                if (!take(',')) break;
            }
            take('='); take('in');
        }
        expression(scope, new Set(['do']), false);
        const next = take('do');
        if (!next) return;
        const loop = createScope(scope, next.end, 'loop');
        for (const { token, type } of names) symbol(token.value, 'variable', token, loop, { type, visibleFrom: next.end });
        parseBlock(loop, new Set(['end']));
        closeScope(loop, take('end')?.end ?? tokenEnd());
    }
    function parseBlock(scope, terminators) {
        while (!eof() && !terminators.has(tokens[index].value)) {
            const before = index, token = tokens[index];
            if (at('local') || at('global')) { index++; localDeclaration(scope, token); }
            else if (at('function')) parseFunctionDeclaration(scope, false);
            else if (at('record') || at('interface') || at('enum')) parseRecord(scope);
            else if (at('type')) parseTypeAlias(scope);
            else if (at('if')) parseIf(scope);
            else if (at('while') || at('for') || at('repeat')) parseLoop(scope);
            else if (take('do')) {
                const block = createScope(scope, token.end);
                parseBlock(block, new Set(['end'])); closeScope(block, take('end')?.end ?? tokenEnd());
            } else if (take('return')) {
                const result = expression(scope);
                if (scope === root && result) exported = result;
                while (take(',')) expression(scope);
            } else if (!assignment(scope)) expression(scope);
            take(';');
            if (index <= before) index++;
        }
    }

    function within(inner, outer) {
        for (let current = inner; current; current = current.parent) if (current === outer) return true;
        return false;
    }
    function functionBoundary(inner, outer) {
        for (let current = inner; current && current !== outer; current = current.parent) if (current.kind === 'function') return true;
        return false;
    }
    function stateAt(owner, initial, writes, offset) {
        let value = initial, uncertain = false;
        const readingScope = scopeAt(offset);
        for (const write of writes) {
            if (write.scope === owner.scope) {
                if (write.at <= offset) { value = write.value; uncertain = false; }
            } else if (within(readingScope, write.scope) && write.at <= offset) {
                value = write.value; uncertain = false;
            } else if (write.at <= offset || functionBoundary(write.scope, owner.scope) ||
                write.scope.kind === 'loop' && within(readingScope, write.scope)) {
                value = undefined; uncertain = true;
            }
        }
        return { value, uncertain };
    }
    function valueAt(value, offset) {
        const state = stateAt(value, value.value, value.writes || [], offset);
        return state.uncertain ? { unknown: true } : state.value;
    }
    function memberAt(owner, name, offset) {
        const initial = owner.members?.[name];
        if (!initial) return undefined;
        if (['record', 'interface', 'enum'].includes(owner.kind)) return initial;
        const writes = [{ at: initial.start, scope: initial.scope, value: initial }, ...(initial.memberWrites || [])];
        const state = stateAt(owner, undefined, writes, offset);
        return state.uncertain ? undefined : state.value;
    }
    function resolveReference(value, offset, seen = new Set()) {
        if (!value) return undefined;
        if (value.imported) return value;
        if (value.table) return value.table;
        if (value.refName) return resolveChain(value.refName, value.parts || [], value.refOffset ?? offset, value.scope, seen);
        return value.function;
    }
    function typeTarget(value, offset, seen) {
        if (value.ownerSymbol) return value.ownerSymbol;
        if (typeof value.type !== 'string') return undefined;
        const type = value.type.trim().replace(/\s*\|\s*nil\b/g, '').replace(/\?$/, '');
        if (!/^[A-Za-z_]\w*(?:\.[A-Za-z_]\w*)*$/.test(type)) return undefined;
        const [name, ...parts] = type.split('.');
        return resolveChain(name, parts, value.start, value.scope, seen);
    }
    function resolveMember(value, parts, offset, seen = new Set()) {
        if (typeof parts === 'string') parts = parts ? parts.split('.') : [];
        if (!value) return undefined;
        if (!parts.length) return value;
        if (seen.has(value)) return undefined;
        seen.add(value);
        if (value.imported && !value.id) return { ...value, member: [value.member, ...parts].filter(Boolean).join('.') };
        // Explicit WS or documentation types describe the member contract;
        // initializer table keys must not replace typed record declarations.
        const declaredType = typeTarget(value, offset, seen);
        if (declaredType && declaredType !== value) return resolveMember(declaredType, parts, offset, seen);
        if (value.writes?.length) {
            const target = resolveReference(valueAt(value, offset), offset, seen);
            return target && target !== value ? resolveMember(target, parts, offset, seen) : undefined;
        }
        let current = value;
        const stored = valueAt(value, offset);
        if (stored?.imported) return { ...stored, member: [stored.member, ...parts].filter(Boolean).join('.'), start: value.start, end: value.end };
        for (let i = 0; i < parts.length; i++) {
            if (!current) return undefined;
            const member = memberAt(current, parts[i], offset);
            if (member) current = member;
            else {
                const alias = resolveReference(valueAt(current, offset), offset, seen);
                const target = alias || typeTarget(current, offset, seen);
                if (!target || target === current) return undefined;
                return resolveMember(target, parts.slice(i), offset, seen);
            }
        }
        return current;
    }
    function resolveChain(name, parts, offset, scope, seen = new Set()) {
        const value = lookup(name, offset, scope);
        return parts.length ? resolveMember(value, parts, offset, seen) : value;
    }
    function tokenIndexAt(offset) {
        let left = 0, right = tokens.length - 1;
        while (left <= right) {
            const middle = (left + right) >> 1, token = tokens[middle];
            if (offset < token.start) right = middle - 1;
            else if (offset >= token.end) left = middle + 1;
            else return middle;
        }
        // VSCode completion/signature positions commonly sit just after a name.
        return right >= 0 && tokens[right].end === offset ? right : -1;
    }
    function chainAt(tokenIndex) {
        if (tokenIndex < 0 || !isName(tokens[tokenIndex])) return undefined;
        let start = tokenIndex;
        while (start >= 2 && ['.', ':'].includes(tokens[start - 1].value) && isName(tokens[start - 2])) start -= 2;
        const name = tokens[start], parts = [];
        for (let i = start + 2; i <= tokenIndex; i += 2) parts.push(tokens[i].value);
        return { name, parts, start, end: tokenIndex };
    }
    function resolve(offset) {
        const tokenIndex = tokenIndexAt(offset), token = tokens[tokenIndex];
        if (token?.declaration) return token.declaration;
        if (token?.reference) return token.reference;
        if (token?.import) return { ...token.import, token: undefined, scope: undefined };
        if (!isName(token)) {
            return symbols.find(value => value.annotation && value.start <= offset && offset < value.end) ||
                annotationReferences.find(value => value.start <= offset && offset < value.end)?.target;
        }
        const chain = chainAt(tokenIndex);
        if (!chain) return undefined;
        const result = resolveChain(chain.name.value, chain.parts, token.start);
        if (result?.imported && !result.id) return { ...result, token: undefined, scope: undefined, start: token.start, end: token.end };
        return result;
    }
    function membersFor(value, offset, seen = new Set()) {
        if (!value) return [];
        if (seen.has(value)) return [];
        seen.add(value);
        if (value.imported && !value.id) return [value];
        const declaredType = typeTarget(value, offset, new Set());
        if (declaredType && declaredType !== value) return membersFor(declaredType, offset, seen);
        if (value.writes?.length) {
            const target = resolveReference(valueAt(value, offset), offset);
            return target && target !== value ? membersFor(target, offset, seen) : [];
        }
        const imported = valueAt(value, offset);
        if (imported?.imported) return [{ ...imported, token: undefined, scope: undefined }];
        const members = Object.keys(value.members || {}).map(name => memberAt(value, name, offset)).filter(Boolean);
        if (members.length) return members;
        const target = resolveReference(imported, offset) || typeTarget(value, offset, new Set());
        return target && target !== value ? membersFor(target, offset, seen) : [];
    }
    function completions(offset) {
        const prefixText = text.slice(0, offset);
        const match = /\b([A-Za-z_]\w*(?:\s*[.:]\s*[A-Za-z_]\w*)*)\s*[.:]\s*([A-Za-z_]\w*)?$/.exec(prefixText);
        if (match) {
            const first = match.index;
            const token = tokens[tokenIndexAt(first)];
            if (token?.start !== first || !isName(token)) return [];
            const [name, ...parts] = match[1].split(/\s*[.:]\s*/);
            const target = resolveChain(name, parts, offset);
            const prefix = match[2] || '';
            return membersFor(target, offset).filter(value => !value.name || value.name.startsWith(prefix)).map(value =>
                value.imported && !value.id ? { ...value, completion: true, prefix } : value);
        }
        const seen = new Set(), result = [];
        for (let scope = scopeAt(offset); scope; scope = scope.parent) for (const value of [...scope.symbols].reverse()) {
            if (value.visibleFrom > offset || seen.has(value.name) || value.implicit) continue;
            seen.add(value.name); result.push(value);
        }
        return result;
    }
    function callAt(offset) {
        const stack = [];
        for (let i = 0; i < tokens.length && tokens[i].start < offset; i++) {
            const token = tokens[i];
            if (['(', '{', '['].includes(token.value)) stack.push({ token, index: i, commas: 0 });
            else if ([')', '}', ']'].includes(token.value)) stack.pop();
            else if (token.value === ',' && stack.length) stack.at(-1).commas++;
        }
        for (let i = stack.length - 1; i >= 0; i--) {
            const item = stack[i];
            if (item.token.value !== '(') continue;
            const callee = tokens[item.index - 1];
            if (!isName(callee)) continue;
            // A function declaration header is not a call site.
            if (callee.declaration?.kind === 'function' && callee.declaration.start === callee.start) continue;
            return { target: resolve(callee.start), activeParameter: item.commas, open: item.token.start,
                start: callee.start, end: callee.end, method: tokens[item.index - 2]?.value === ':' };
        }
        return undefined;
    }
    function identity(value) {
        if (value?.id) return value.id;
        if (value?.imported) return `import:${value.imported}:${value.member || ''}`;
        return undefined;
    }
    function references(offset) {
        const target = resolve(offset), id = identity(target);
        if (!id) return [];
        const result = [];
        for (const token of tokens) {
            if (!isName(token) && !token.import) continue;
            if (identity(resolve(token.start)) === id) result.push({ start: token.start, end: token.end,
                declaration: token.declaration?.id === target.id });
        }
        return result;
    }

    parseBlock(root, new Set());
    // Standalone EmmyLua type declarations remain useful in a .wd even when
    // there is no following runtime table. Their types describe editor metadata.
    for (const block of documentationBlocks(text)) {
        const doc = { ...parseDocumentation(block.lines), start: block.start, end: block.end };
        const scope = scopeAt(block.start);
        if (doc.class && !symbols.some(value => value.annotation && value.start === doc.class.start ||
            value.doc?.start === block.start && value.annotationClass)) {
            const token = { start: doc.class.start ?? block.start, end: doc.class.end ?? block.end };
            const value = symbol(doc.class.name, 'record', token, scope, { visibleFrom: 0,
                rangeStart: block.start, rangeEnd: block.end, annotation: true });
            // Reuse the normal annotation merger without making another class.
            applyDocumentation(value, doc);
        }
        if (doc.alias) {
            const token = { start: doc.alias.start ?? block.start, end: doc.alias.end ?? block.end };
            symbol(doc.alias.name, 'type', token, scope, { type: doc.alias.type, doc, visibleFrom: 0,
                rangeStart: block.start, rangeEnd: block.end, annotation: true });
        }
        const fn = symbols.find(value => value.doc?.start === block.start && value.kind === 'function');
        for (const parameter of doc.params || []) {
            const target = fn?.parameters.find(value => value.name === parameter.name)?.symbol;
            if (target && parameter.start !== undefined) annotationReferences.push({ start: parameter.start, end: parameter.end, target });
        }
        // Resolve named documentation types, not arbitrary words in prose.
        for (const line of block.lines) {
            const tag = /^\s*@(param|field|return|type|alias|class|overload)\b\s*/.exec(line.text);
            if (!tag || line.contentStart === undefined) continue;
            let begin = tag[0].length;
            if (tag[1] === 'field') begin += /^(?:(?:private|protected|public|package)\s+)?/.exec(line.text.slice(begin))[0].length;
            if (['param', 'field', 'alias', 'class'].includes(tag[1])) {
                const name = /^(?:\.\.\.|[A-Za-z_][\w.]*)(?:\?)?\s*/.exec(line.text.slice(begin));
                if (!name) continue;
                begin += name[0].length;
                if (tag[1] === 'class') {
                    const colon = /^:\s*/.exec(line.text.slice(begin));
                    if (!colon) continue;
                    begin += colon[0].length;
                }
            }
            const finish = typeEnd(line.text, begin);
            const candidates = lex(line.text.slice(begin, finish));
            for (let i = 0; i < candidates.length; i++) {
                const candidate = candidates[i];
                if (!isName(candidate) || candidates[i - 1]?.value === '.') continue;
                const offset = line.contentStart + begin + candidate.start;
                const name = candidate.value, parts = [];
                let end = candidate.end;
                while (candidates[i + 1]?.value === '.' && isName(candidates[i + 2])) {
                    parts.push(candidates[i + 2].value); end = candidates[i + 2].end; i += 2;
                }
                const target = resolveChain(name, parts, offset, scope);
                if (target && (target.imported && !target.id || ['record', 'interface', 'enum', 'type'].includes(target.kind)))
                    annotationReferences.push({ start: offset, end: line.contentStart + begin + end, target });
            }
        }
    }
    let target = resolveReference(exported, text.length);
    const exports = Object.create(null);
    const exportCopies = new Map();
    function exportSymbol(value) {
        const actual = resolveReference(value.value, text.length);
        if (actual?.id && actual !== value) value = actual;
        if (!Object.keys(value.members || {}).length) return value;
        if (exportCopies.has(value)) return exportCopies.get(value);
        const copy = { ...value, members: Object.create(null) };
        exportCopies.set(value, copy);
        for (const name of Object.keys(value.members)) {
            const member = memberAt(value, name, text.length);
            if (member) copy.members[name] = exportSymbol(member);
        }
        return copy;
    }
    if (target?.members) for (const name of Object.keys(target.members)) {
        const value = memberAt(target, name, text.length);
        if (!value) continue;
        exports[name] = exportSymbol(value);
    }
    if (target?.kind === 'function' || target?.kind === 'record') target.exported = true;
    return { file, text, tokens, symbols, imports, exports, exported: target, scopes, annotationReferences,
        resolve, symbolAt: resolve, completions, visible: completions, callAt, references, resolveMember,
        membersFor, lookup, scopeAt };
}

module.exports = { analyze, lex, tokenize: lex, packageInfo };

'use strict';

// EmmyLua-style documentation is editor metadata. WS source annotations and
// ws check remain the authority for actual language types and permissions.
const ANNOTATION_TAGS = Object.freeze([
    ['param', 'Parameter name, type and description'], ['return', 'Return type, optional name and description'],
    ['class', 'Named documentation class and optional base'], ['field', 'Documentation class field'],
    ['type', 'Documentation type of a value'], ['alias', 'Named documentation type alias'],
    ['generic', 'Documentation type parameters'], ['vararg', 'Type of variadic parameters'],
    ['overload', 'Additional documentation signature'], ['see', 'Related symbol or reference'],
    ['deprecated', 'Mark a symbol as deprecated'], ['private', 'Document private visibility'],
    ['protected', 'Document protected visibility'], ['public', 'Document public visibility'],
    ['async', 'Document an asynchronous function'], ['nodiscard', 'Document a result that should be used'],
].map(([name, description]) => Object.freeze({ name, description })));

const identifier = /[A-Za-z_][A-Za-z0-9_.]*/y;
const skipSpace = (text, start) => { while (/[ \t]/.test(text[start] || '') && start < text.length) start++; return start; };
const cleanDescription = text => text.trim().replace(/^[@#]\s*/, '');

function quotedEnd(text, start) {
    const quote = text[start];
    let offset = start + 1;
    while (offset < text.length) {
        if (text[offset] === '\\') offset += 2;
        else if (text[offset++] === quote) return offset;
    }
    return text.length;
}

function balancedEnd(text, start, opening, closing) {
    let depth = 1, offset = start + 1;
    while (offset < text.length) {
        if (text[offset] === '"' || text[offset] === "'") { offset = quotedEnd(text, offset); continue; }
        if (text[offset] === opening) depth++;
        else if (text[offset] === closing && --depth === 0) return offset + 1;
        offset++;
    }
    return text.length;
}

// Consume one documentation type while retaining its original spelling. In
// particular, spaces and commas in fun(...), table<K,V> and unions belong to
// the type, rather than its following prose description.
function typeEnd(text, start = 0, depth = 0) {
    let offset = skipSpace(text, start);
    if (depth >= 64) return offset;
    const first = offset;
    if (text[offset] === '"' || text[offset] === "'") offset = quotedEnd(text, offset);
    else if (text[offset] === '(') offset = balancedEnd(text, offset, '(', ')');
    else if (text[offset] === '{') offset = balancedEnd(text, offset, '{', '}');
    else if (text.startsWith('...', offset)) offset += 3;
    else {
        identifier.lastIndex = offset;
        const name = identifier.exec(text);
        if (name) {
            offset = identifier.lastIndex;
            const next = skipSpace(text, offset);
            if ((name[0] === 'fun' || name[0] === 'function') && text[next] === '(') {
                offset = balancedEnd(text, next, '(', ')');
                const result = skipSpace(text, offset);
                if (text[result] === ':') {
                    offset = typeEnd(text, result + 1, depth + 1);
                    while (text[skipSpace(text, offset)] === ',') {
                        const nextType = skipSpace(text, offset) + 1;
                        const end = typeEnd(text, nextType, depth + 1);
                        if (end <= skipSpace(text, nextType)) break;
                        offset = end;
                    }
                }
            }
        } else {
            const literal = /^-?\d+(?:\.\d+)?/.exec(text.slice(offset));
            if (literal) offset += literal[0].length;
        }
    }
    if (offset === first) return first;
    while (offset < text.length) {
        const next = skipSpace(text, offset);
        if (text[next] === '<') offset = balancedEnd(text, next, '<', '>');
        else if (text.startsWith('[]', next)) offset = next + 2;
        else if (text[next] === '?') offset = next + 1;
        else if (text[next] === '|') {
            const right = skipSpace(text, next + 1), end = typeEnd(text, right, depth + 1);
            if (end <= right) break;
            offset = end;
        } else break;
    }
    return offset;
}

function typed(text) {
    const start = skipSpace(text, 0), end = typeEnd(text, start);
    return { type: text.slice(start, end).trim(), description: cleanDescription(text.slice(end)), end };
}

function splitTopLevel(text) {
    const result = [];
    let start = 0, offset = 0;
    const closing = [];
    const pairs = { '(': ')', '[': ']', '{': '}', '<': '>' };
    while (offset < text.length) {
        if (text[offset] === '"' || text[offset] === "'") { offset = quotedEnd(text, offset); continue; }
        if (pairs[text[offset]]) closing.push(pairs[text[offset]]);
        else if (closing.at(-1) === text[offset]) closing.pop();
        else if (text[offset] === ',' && closing.length === 0) { result.push(text.slice(start, offset).trim()); start = offset + 1; }
        offset++;
    }
    result.push(text.slice(start).trim());
    return result.filter(Boolean);
}

function named(text, line, prefixLength = 0) {
    const match = /^\s*(\.\.\.|[A-Za-z_][\w.]*)(\?)?(?:\s+|$)/.exec(text);
    if (!match) return undefined;
    const details = typed(text.slice(match[0].length));
    const result = { name: match[1], optional: Boolean(match[2]), type: details.type, description: details.description };
    if (line.contentStart !== undefined) {
        result.start = line.contentStart + prefixLength + match[0].indexOf(match[1]);
        result.end = result.start + match[1].length;
    }
    return result;
}

function normalizeLine(line) {
    if (typeof line !== 'string') return line;
    return { text: line.replace(/^[ \t]*---[ \t]?/, '') };
}

function parseDocumentation(lines) {
    const doc = { summary: '', description: '', params: [], returns: [], fields: [], generic: [], overloads: [], see: [],
        deprecated: false, async: false, tags: [] };
    const prose = [];
    for (const raw of lines) {
        const line = normalizeLine(raw), text = line.text.trim();
        const match = /^@([A-Za-z][\w-]*)\b\s*(.*)$/.exec(text);
        if (!match) {
            if (doc.alias && /^\|/.test(text)) {
                const alternative = typed(text.slice(1));
                if (alternative.type) doc.alias.type += (doc.alias.type ? ' | ' : '') + alternative.type;
            } else prose.push(line.text.trim());
            continue;
        }
        const tag = match[1], body = match[2];
        const prefixLength = line.text.indexOf(body, line.text.indexOf('@') + tag.length + 1);
        doc.tags.push({ name: tag, value: body });
        if (tag === 'param') {
            const value = named(body, line, prefixLength);
            if (value) doc.params.push(value);
        } else if (tag === 'return') {
            let rest = body;
            while (rest.trim()) {
                const value = typed(rest);
                if (!value.type) break;
                let offset = skipSpace(rest, value.end);
                const name = /^([A-Za-z_]\w*)(?=\s*[,\s]|$)/.exec(rest.slice(offset));
                // The explicit @/# marker leaves older EmmyLua descriptions
                // unambiguous. Modern named returns are accepted as metadata.
                if (name && rest[offset] !== '@' && rest[offset] !== '#') {
                    value.name = name[1]; offset += name[0].length;
                }
                offset = skipSpace(rest, offset);
                if (rest[offset] === ',') {
                    value.description = ''; doc.returns.push({ type: value.type, ...(value.name ? { name: value.name } : {}), description: '' });
                    rest = rest.slice(offset + 1); continue;
                }
                value.description = cleanDescription(rest.slice(offset));
                doc.returns.push({ type: value.type, ...(value.name ? { name: value.name } : {}), description: value.description });
                break;
            }
        } else if (tag === 'field') {
            const visibility = /^(public|protected|private)\s+/.exec(body);
            const fieldBody = visibility ? body.slice(visibility[0].length) : body;
            const value = named(fieldBody, line, prefixLength + (visibility?.[0].length || 0));
            if (value) { if (visibility) value.visibility = visibility[1]; doc.fields.push(value); }
        } else if (tag === 'class') {
            const name = /^([A-Za-z_][\w.]*)(?:\s*<[^>]*>)?/.exec(body);
            if (name) {
                let rest = body.slice(name[0].length).trim();
                const value = { name: name[1], description: '' };
                if (rest.startsWith(':')) { const base = typed(rest.slice(1)); value.base = base.type; value.description = base.description; }
                else value.description = cleanDescription(rest);
                if (line.contentStart !== undefined) { value.start = line.contentStart + prefixLength; value.end = value.start + name[1].length; }
                doc.class = value;
            }
        } else if (tag === 'alias') {
            const value = named(body, line, prefixLength);
            if (value) doc.alias = value;
        } else if (tag === 'type') {
            const value = typed(body); doc.type = value.type;
            if (value.description) prose.push(value.description);
        } else if (tag === 'generic') {
            for (const part of splitTopLevel(body)) {
                const name = /^([A-Za-z_]\w*)(?:\s*:\s*(.*))?$/.exec(part);
                if (name) doc.generic.push({ name: name[1], ...(name[2] ? { bound: name[2].trim() } : {}) });
            }
        } else if (tag === 'vararg') {
            doc.vararg = { name: '...', ...typed(body) }; delete doc.vararg.end;
            doc.params.push(doc.vararg);
        } else if (tag === 'overload') {
            const value = typed(body); if (value.type) doc.overloads.push(value.type);
        } else if (tag === 'see') {
            if (body) doc.see.push(body);
        } else if (tag === 'deprecated') {
            doc.deprecated = true; doc.deprecatedDescription = body;
        } else if (['private', 'protected', 'public'].includes(tag)) doc.visibility = tag;
        else if (tag === 'async' || tag === 'nodiscard') doc[tag] = true;
    }
    doc.description = prose.join('\n').trim();
    doc.summary = prose.find(line => line.trim()) || '';
    return doc;
}

let cachedText, cachedBlocks;
function documentationBlocks(text) {
    if (text === cachedText) return cachedBlocks;
    const lines = [];
    let offset = 0;
    while (offset < text.length) {
        const comment = text.startsWith('--', offset), start = offset;
        const content = offset + (comment ? 2 : 0);
        const long = /^\[(=*)\[/.exec(text.slice(content));
        if (long) {
            const close = ']' + long[1] + ']', found = text.indexOf(close, content + long[0].length);
            offset = found < 0 ? text.length : found + close.length;
        } else if (comment) {
            const newline = text.indexOf('\n', offset);
            offset = newline < 0 ? text.length : newline;
            const lineStart = text.lastIndexOf('\n', start - 1) + 1;
            if (text.startsWith('---', start) && text[start + 3] !== '-' && /^[ \t]*$/.test(text.slice(lineStart, start))) {
                let contentStart = start + 3;
                if (text[contentStart] === ' ') contentStart++;
                lines.push({ text: text.slice(contentStart, offset).replace(/\r$/, ''), start: lineStart,
                    markerStart: start, contentStart, end: offset - (text[offset - 1] === '\r' ? 1 : 0) });
            }
        } else if (text[offset] === '"' || text[offset] === "'") offset = quotedEnd(text, offset);
        else offset++;
    }
    const blocks = [];
    for (const line of lines) {
        const previous = blocks.at(-1);
        if (previous && /^\r?\n[ \t]*$/.test(text.slice(previous.end, line.markerStart))) {
            previous.lines.push(line); previous.end = line.end;
        } else blocks.push({ start: line.start, end: line.end, lines: [line] });
    }
    cachedText = text; cachedBlocks = blocks;
    return blocks;
}

function documentationBefore(text, offset) {
    if (!Number.isInteger(offset) || offset < 0 || offset > text.length) return undefined;
    const lineStart = text.lastIndexOf('\n', offset - 1) + 1;
    const block = documentationBlocks(text).findLast(value => value.end <= lineStart);
    if (!block || !/^\r?\n$/.test(text.slice(block.end, lineStart))) return undefined;
    return { ...parseDocumentation(block.lines), start: block.start, end: block.end };
}

module.exports = { ANNOTATION_TAGS, documentationBefore, documentationBlocks, parseDocumentation, typeEnd, splitTopLevel };

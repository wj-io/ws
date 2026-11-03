'use strict';

const path = require('node:path');
const fs = require('node:fs');
const { sdkDiagnosticFile, normalizeSdkIndex } = require('./compiler');

// Preserve offsets/newlines while hiding strings and comments. This is only a
// conservative SDK lookup, not a type checker or substitute for ws check.
function maskLiterals(text) {
    const values = text.split('');
    let offset = 0;
    const hide = (start, end) => {
        for (let index = start; index < end; index++) if (!/[\r\n]/.test(values[index])) values[index] = ' ';
    };
    while (offset < text.length) {
        const comment = text.startsWith('--', offset);
        const content = offset + (comment ? 2 : 0);
        const long = /^\[(=*)\[/.exec(text.slice(content));
        if (long) {
            const closing = ']' + long[1] + ']';
            const found = text.indexOf(closing, content + long[0].length);
            const end = found < 0 ? text.length : found + closing.length;
            hide(offset, end); offset = end;
        } else if (comment) {
            const found = text.indexOf('\n', offset);
            const end = found < 0 ? text.length : found;
            hide(offset, end); offset = end;
        } else if (text[offset] === '"' || text[offset] === "'") {
            const quote = text[offset];
            let end = offset + 1;
            while (end < text.length && text[end] !== quote) end += text[end] === '\\' ? 2 : 1;
            end = Math.min(text.length, end + 1);
            hide(offset, end); offset = end;
        } else offset++;
    }
    return values.join('');
}

function imports(text) {
    const mask = maskLiterals(text);
    const found = [];
    const pattern = /\brequire\s*(?:\(\s*)?(["'])([A-Za-z_]\w*(?:\.[A-Za-z_]\w*)*)\1/g;
    for (const match of text.matchAll(pattern)) {
        if (mask.slice(match.index, match.index + 7) !== 'require') continue;
        const start = match.index + match[0].indexOf(match[2]);
        found.push({ module: match[2], start, end: start + match[2].length, requireStart: match.index, requireEnd: match.index + match[0].length });
    }
    return found;
}

function aliasModule(text, alias, before) {
    const mask = maskLiterals(text);
    const binding = new RegExp(`^[ \\t]*local[ \\t]+${alias}[ \\t]*=[ \\t]*$`);
    for (const item of imports(text.slice(0, before))) {
        const lineStart = text.lastIndexOf('\n', item.requireStart - 1) + 1;
        if (!binding.test(text.slice(lineStart, item.requireStart))) continue;
        // Only an initial top-level import is supported. Stop on reassignment,
        // parameter shadowing, passing the alias as a value or ambiguous syntax.
        if (/\b(function|then|do|repeat|record|interface|enum)\b/.test(mask.slice(0, lineStart))) continue;
        const tail = mask.slice(item.requireEnd, before);
        const occurrences = new RegExp(`\\b${alias}\\b`, 'g');
        if ([...tail.matchAll(occurrences)].some(value => !/^\s*\./.test(tail.slice(value.index + alias.length)))) continue;
        return item.module;
    }
    return undefined;
}

function normalizeIndex(value) {
    return normalizeSdkIndex(value);
}

function moduleMembers(module) {
    if (!module) return [];
    const prefix = (module.symbol_prefix || (module.name.startsWith('ws.') ? module.name.slice(3) : module.name)) + '.';
    // Userdata methods live in the SDK index too, but are not members of the
    // module returned by require. Inferring object values needs type reports.
    return module.apis.filter(api => api.member ? !api.owner && api.kind !== 'method' : api.name.startsWith(prefix));
}

function sdkDirectory(extensionPath) {
    const bundled = path.join(extensionPath, 'sdk');
    if (fs.existsSync(path.join(bundled, 'index.json'))) return bundled;
    // A source checkout uses the same generated SDK before VSIX packaging.
    const development = path.resolve(extensionPath, '../../language/sdk');
    return fs.existsSync(path.join(development, 'index.json')) ? development : bundled;
}

function registerSdkProviders(vscode, extensionPath) {
    const sdkRoot = sdkDirectory(extensionPath);
    let modules;
    try { modules = normalizeIndex(JSON.parse(fs.readFileSync(path.join(sdkRoot, 'index.json'), 'utf8'))); }
    catch (error) {
        if (error.code !== 'ENOENT') void vscode.window.showErrorMessage(`WS SDK catalog is invalid: ${error.message}`);
        return [];
    } // Source checkout before packaging may not have SDK yet.
    const byName = new Map(modules.map(module => [module.name, module]));
    const selector = { language: 'ws', scheme: 'file' };
    const markdown = (signature, description) => {
        const value = new vscode.MarkdownString();
        if (signature) value.appendCodeblock(signature, 'ws');
        if (description) { value.appendMarkdown('\n\n'); value.appendText(Array.isArray(description) ? description.join('\n\n') : description); }
        value.isTrusted = false;
        return value;
    };
    const moduleAt = (document, position) => {
        const offset = document.offsetAt(position);
        return imports(document.getText()).find(value => offset >= value.start && offset <= value.end);
    };
    const memberAt = (document, position, completing = false) => {
        const text = document.getText();
        const offset = document.offsetAt(position);
        const prefix = text.slice(0, offset);
        const match = completing ? /\b([A-Za-z_]\w*)\s*\.\s*(\w*)$/.exec(prefix) :
            [...text.matchAll(/\b([A-Za-z_]\w*)\s*\.\s*([A-Za-z_]\w*)/g)].find(value => offset >= value.index && offset <= value.index + value[0].length);
        if (!match) return undefined;
        const start = completing ? offset - match[0].length : match.index;
        if (maskLiterals(text).slice(start, start + match[1].length) !== match[1]) return undefined;
        const name = aliasModule(text, match[1], offset);
        return { module: byName.get(name), member: match[2] };
    };
    const declaration = (module, api) => {
        const relative = api?.path || module.path;
        if (typeof relative !== 'string') return undefined;
        let file;
        try { file = sdkDiagnosticFile('@sdk/' + relative, sdkRoot); }
        catch { return undefined; }
        const line = Math.max(0, (api?.line || module.line || 1) - 1);
        return new vscode.Location(vscode.Uri.file(file), new vscode.Position(line, 0));
    };
    return [
        vscode.languages.registerCompletionItemProvider(selector, {
            provideCompletionItems(document, position) {
                const text = document.getText(new vscode.Range(new vscode.Position(0, 0), position));
                const requireMatch = /\brequire\s*(?:\(\s*)?(["'])([A-Za-z0-9_.]*)$/.exec(text);
                if (requireMatch && maskLiterals(text).slice(requireMatch.index, requireMatch.index + 7) === 'require') {
                    const typeImport = /\btype\s+[A-Za-z_]\w*\s*=\s*$/.test(text.slice(0, requireMatch.index));
                    return modules.filter(module => (typeImport || module.scope !== 'declarations') && module.name.startsWith(requireMatch[2])).map(module => {
                        const item = new vscode.CompletionItem(module.name, vscode.CompletionItemKind.Module);
                        item.insertText = module.name;
                        item.detail = module.scope || 'WS framework';
                        item.range = new vscode.Range(document.positionAt(text.length - requireMatch[2].length), position);
                        item.documentation = markdown('', `${module.summary || `WS framework module ${module.name}`}\n\nScope: ${module.scope || 'business'}`);
                        return item;
                    });
                }
                const found = memberAt(document, position, true);
                return moduleMembers(found?.module).map(api => {
                    const name = api.member || api.name.split(/[.:]/).pop();
                    const item = new vscode.CompletionItem(name, api.kind === 'value' ? vscode.CompletionItemKind.Value : vscode.CompletionItemKind.Function);
                    item.detail = api.signature;
                    item.documentation = markdown(api.signature, api.description || api.summary);
                    return item;
                });
            },
        }, '.', '"', "'"),
        vscode.languages.registerHoverProvider(selector, {
            provideHover(document, position) {
                const imported = moduleAt(document, position);
                if (imported) {
                    const module = byName.get(imported.module);
                    if (module) return new vscode.Hover(markdown(module.name, `${module.summary || 'WS framework declarations; runtime availability still depends on the capability profile.'}\n\nScope: ${module.scope || 'business'}`));
                }
                const found = memberAt(document, position);
                const api = moduleMembers(found?.module).find(value => (value.member || value.name.split(/[.:]/).pop()) === found.member);
                return api ? new vscode.Hover(markdown(api.signature, api.description || api.summary)) : undefined;
            },
        }),
        vscode.languages.registerDefinitionProvider(selector, {
            provideDefinition(document, position) {
                const imported = moduleAt(document, position);
                if (imported && byName.has(imported.module)) return declaration(byName.get(imported.module));
                const found = memberAt(document, position);
                const api = moduleMembers(found?.module).find(value => (value.member || value.name.split(/[.:]/).pop()) === found.member);
                return api ? declaration(found.module, api) : undefined;
            },
        }),
    ];
}

module.exports = { registerSdkProviders, normalizeIndex, moduleMembers, sdkDirectory, maskLiterals, imports, aliasModule };

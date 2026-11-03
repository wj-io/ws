'use strict';

const fs = require('node:fs/promises');
const path = require('node:path');
const { analyze, lex, packageInfo } = require('./symbols');
const { sdkDirectory, normalizeIndex } = require('./sdk');
const { sdkDiagnosticFile, inside } = require('./compiler');
const { ANNOTATION_TAGS, documentationBlocks, splitTopLevel } = require('./emmy');

const MAX_FILES = 4096;
const MAX_FILE_BYTES = 2 * 1024 * 1024;
const MAX_INDEX_BYTES = 32 * 1024 * 1024;
const EXCLUDED = new Set(['.git', '.hg', '.svn', 'node_modules', 'vendor', 'build', 'dist', '.ws-build', '.ws-test', '.ws-gen', '.ws-run']);
const sourceFile = file => /\.(?:ws|wd)$/.test(file) && path.basename(file) !== 'package.wd';
const identity = symbol => symbol && `${symbol.file}:${symbol.start}:${symbol.end}`;

function modulePath(name) {
    if (!/^[A-Za-z_]\w*(?:\.[A-Za-z_]\w*)*$/.test(name)) return undefined;
    const role = /\.(test|gen)$/.exec(name);
    return role ? name.slice(0, -role[0].length).replace(/\./g, '/') + role[0] : name.replace(/\./g, '/');
}

class WorkspaceIndex {
    constructor(vscode, extensionPath) {
        this.vscode = vscode;
        this.sdkRoot = sdkDirectory(extensionPath);
        this.models = new Map();
        this.scans = new Map();
        this.imports = new Map();
        this.disposed = false;
        try { this.sdk = normalizeIndex(JSON.parse(require('node:fs').readFileSync(path.join(this.sdkRoot, 'index.json'), 'utf8'))); }
        catch { this.sdk = []; }
        this.byModule = new Map(this.sdk.map(item => [item.name, item]));
    }

    settings(document) {
        const folder = this.vscode.workspace.getWorkspaceFolder(document.uri);
        if (!folder || folder.uri.scheme !== 'file') return undefined;
        const configuration = this.vscode.workspace.getConfiguration('wsLanguage', document.uri);
        const configured = configuration.get('profile', 'server');
        const profile = /\.gen\.ws$/.test(document.uri.fsPath) && configured !== 'script' ? 'gen' : configured;
        return { root: path.resolve(folder.uri.fsPath, configuration.get('projectRoot', '') || '.'), profile };
    }

    invalidate(file) {
        if (file) this.models.delete(path.resolve(file));
        else this.models.clear();
        this.scans.clear();
        this.imports.clear();
    }

    async files(root, token) {
        if (this.disposed || token?.isCancellationRequested) return [];
        root = path.resolve(root);
        const cached = this.scans.get(root);
        if (cached && Date.now() - cached.time < 1500) return cached.promise;
        const promise = (async () => {
            const result = [];
            const pending = [root];
            let bytes = 0;
            let visited = 0;
            while (pending.length && result.length < MAX_FILES && bytes < MAX_INDEX_BYTES && visited < MAX_FILES * 4) {
                if (this.disposed || token?.isCancellationRequested) return [];
                const directory = pending.pop();
                let entries;
                try { entries = await fs.readdir(directory, { withFileTypes: true }); } catch { continue; }
                entries.sort((a, b) => a.name.localeCompare(b.name));
                for (const entry of entries) {
                    if (++visited > MAX_FILES * 4) break;
                    const file = path.join(directory, entry.name);
                    if (entry.isSymbolicLink()) continue;
                    if (entry.isDirectory()) {
                        if (!EXCLUDED.has(entry.name) && !entry.name.startsWith('.')) pending.push(file);
                    } else if (entry.isFile() && /\.(?:ws|wd)$/.test(entry.name)) {
                        const size = (await fs.stat(file).catch(() => undefined))?.size;
                        if (size === undefined || size > MAX_FILE_BYTES || bytes + size > MAX_INDEX_BYTES) continue;
                        bytes += size;
                        result.push(file);
                        if (result.length >= MAX_FILES) break;
                    }
                }
            }
            return result.sort();
        })();
        this.scans.set(root, { time: Date.now(), promise });
        promise.then(() => { if (token?.isCancellationRequested && this.scans.get(root)?.promise === promise) this.scans.delete(root); });
        return promise;
    }

    async text(file) {
        const open = (this.vscode.workspace.textDocuments || []).find(document => document.uri.scheme === 'file' && path.resolve(document.uri.fsPath) === file && !document.isClosed);
        if (open) {
            const text = open.getText();
            return Buffer.byteLength(text, 'utf8') <= MAX_FILE_BYTES ? text : undefined;
        }
        try {
            const metadata = await fs.lstat(file);
            if (!metadata.isFile() || metadata.isSymbolicLink() || metadata.size > MAX_FILE_BYTES) return undefined;
            return await fs.readFile(file, 'utf8');
        } catch { return undefined; }
    }

    async model(file, document) {
        if (this.disposed) return undefined;
        file = path.resolve(file);
        document ||= (this.vscode.workspace.textDocuments || []).find(value => value.uri.scheme === 'file' && path.resolve(value.uri.fsPath) === file && !value.isClosed);
        const old = this.models.get(file);
        let stamp;
        if (!document) {
            const stat = await fs.lstat(file).catch(() => undefined);
            if (!stat?.isFile() || stat.isSymbolicLink() || stat.size > MAX_FILE_BYTES) return undefined;
            stamp = `${stat.mtimeMs}:${stat.ctimeMs}:${stat.size}`;
            if (old?.diskStamp === stamp) return old;
        }
        const text = document?.getText() ?? await this.text(file);
        if (text === undefined || Buffer.byteLength(text, 'utf8') > MAX_FILE_BYTES) return undefined;
        if (old?.text === text) { old.diskStamp = stamp; return old; }
        let model;
        try { model = analyze(text, file); } catch { return undefined; }
        model.diskStamp = stamp;
        for (const symbol of model.symbols) symbol.file = file;
        this.models.set(file, model);
        if (this.models.size > MAX_FILES + 128) this.models.delete(this.models.keys().next().value);
        return model;
    }

    async owner(file, root) {
        let directory = path.dirname(file);
        while (inside(root, directory)) {
            const text = await this.text(path.join(directory, 'package.wd'));
            if (text !== undefined) {
                const info = packageInfo(text);
                return info ? { ...info, directory } : undefined;
            }
            if (directory === root) break;
            directory = path.dirname(directory);
        }
        return undefined;
    }

    async regularBelow(root, file) {
        if (!inside(root, file)) return false;
        let current = root;
        const parts = path.relative(root, file).split(path.sep);
        for (let number = 0; number < parts.length; number++) {
            current = path.join(current, parts[number]);
            const metadata = await fs.lstat(current).catch(() => undefined);
            if (!metadata) return number === parts.length - 1;
            if (metadata.isSymbolicLink()) return false;
            if (number < parts.length - 1 && !metadata.isDirectory()) return false;
        }
        return true;
    }

    async importFile(name, from, typeOnly = false, token) {
        if (this.disposed || token?.isCancellationRequested) return undefined;
        const key = `${from}:${name}:${Boolean(typeOnly)}`;
        const cached = this.imports.get(key);
        if (cached && Date.now() - cached.time < 1500) return cached.promise;
        const promise = this.resolveImportFile(name, from, typeOnly, token);
        this.imports.set(key, { time: Date.now(), promise });
        promise.then(() => { if (token?.isCancellationRequested && this.imports.get(key)?.promise === promise) this.imports.delete(key); });
        return promise;
    }

    async resolveImportFile(name, from, typeOnly = false, token) {
        if (token?.isCancellationRequested) return undefined;
        if (inside(this.sdkRoot, from)) {
            const sdk = this.byModule.get(name);
            try { return sdk && sdkDiagnosticFile('@sdk/' + sdk.path, this.sdkRoot); } catch { return undefined; }
        }
        const settings = this.settings({ uri: { scheme: 'file', fsPath: from } });
        if (!settings || !await this.regularBelow(settings.root, from)) return undefined;
        const relative = modulePath(name);
        if (!relative || /(?:^|\.)package$/.test(name)) return undefined;
        const files = new Set(await this.files(settings.root, token));
        for (const open of this.vscode.workspace.textDocuments || []) if (open.uri.scheme === 'file' && !open.isClosed && await this.regularBelow(settings.root, open.uri.fsPath)) files.add(path.resolve(open.uri.fsPath));
        const own = await this.owner(from, settings.root);
        const directories = [...new Set([own?.directory, settings.root].filter(Boolean))];
        const candidates = [];
        for (const directory of directories) for (const suffix of ['', '/init']) {
            const stem = path.resolve(directory, relative + suffix);
            if (inside(settings.root, stem)) for (const extension of ['.wd', '.ws']) if (files.has(stem + extension)) candidates.push(stem + extension);
        }
        const sdk = this.byModule.get(name);
        const tool = settings.profile === 'gen' || settings.profile === 'script' || /\.gen\.ws$/.test(from);
        const testing = settings.profile === 'test' && /\.test\.ws$/.test(from);
        if (sdk) {
            if (tool && name.startsWith('ws.') && !(typeOnly && name === 'ws.types')) return undefined;
            if (name === 'ws.test' && !testing) return undefined;
            if (!typeOnly && sdk.scope === 'declarations') return undefined;
            if (!typeOnly && sdk.profiles?.length && !sdk.profiles.includes(settings.profile === 'script' ? 'run' : settings.profile)) return undefined;
            if (!name.startsWith('ws.') && !typeOnly && candidates.length) return undefined;
            try { return sdkDiagnosticFile('@sdk/' + sdk.path, this.sdkRoot); } catch { return undefined; }
        }
        if (/\.(test|gen)$/.test(name)) {
            const alternate = name.replace(/\./g, '/');
            for (const directory of directories) for (const suffix of ['', '/init']) for (const extension of ['.wd', '.ws']) if (files.has(path.join(directory, alternate + suffix + extension))) return undefined;
        }
        const valid = candidates.filter(file => !/\.(?:test|gen)\/init\.w[sd]$/.test(file));
        const stems = [...new Set(valid.map(file => file.replace(/\.wd$/, '.ws')))];
        if (stems.length !== 1) return undefined;
        const stem = stems[0];
        const selected = typeOnly && files.has(stem.replace(/\.ws$/, '.wd')) ? stem.replace(/\.ws$/, '.wd') : stem;
        if (!files.has(selected) || /\.gen\.w[sd]$/.test(selected) || (/(?:\.test|_test)\.w[sd]$/.test(selected) && !testing)) return undefined;
        const target = await this.owner(selected, settings.root);
        if (!target || (!target.public && (!own || own.public || (own.owner || own.module) !== (target.owner || target.module)))) return undefined;
        return selected;
    }

    async resolve(target, from, token, seen = new Set()) {
        if (!target || token?.isCancellationRequested || seen.size > 32) return undefined;
        if (!target.imported) return target;
        const key = `${from}:${target.imported}:${target.member || ''}`;
        if (seen.has(key)) return undefined;
        seen.add(key);
        const file = await this.importFile(target.imported, from, target.typeOnly, token);
        if (!file) return undefined;
        const model = await this.model(file);
        if (!model) return undefined;
        if (!target.member) return { file, start: 0, end: 0, kind: 'module', name: target.imported, model, importedTarget: model.exported };
        const parts = target.member.split('.');
        let value = model.exports?.[parts.shift()];
        for (const part of parts) {
            if (value?.imported) value = await this.resolve(value, file, token, seen);
            value = value?.members?.[part];
        }
        if (value?.imported) return this.resolve(value, file, token, seen);
        return value;
    }

    async at(document, position, token) {
        const model = await this.model(document.uri.fsPath, document);
        if (!model) return {};
        const raw = model.resolve(document.offsetAt(position));
        return { model, raw, symbol: await this.resolve(raw, model.file, token) };
    }

    async snapshot(document, token) {
        const settings = document && this.settings(document);
        const roots = settings ? [settings.root] : (this.vscode.workspace.workspaceFolders || []).filter(folder => folder.uri.scheme === 'file').map(folder => {
            const config = this.vscode.workspace.getConfiguration('wsLanguage', folder.uri);
            return path.resolve(folder.uri.fsPath, config.get('projectRoot', '') || '.');
        });
        const files = new Set();
        for (const root of roots) for (const file of await this.files(root, token)) if (sourceFile(file)) files.add(file);
        for (const open of this.vscode.workspace.textDocuments || []) if (open.uri.scheme === 'file' && sourceFile(open.uri.fsPath) && !open.isClosed) {
            for (const root of roots) if (await this.regularBelow(root, open.uri.fsPath)) { files.add(path.resolve(open.uri.fsPath)); break; }
        }
        const models = [];
        for (const file of files) {
            if (token?.isCancellationRequested || this.disposed) break;
            const model = await this.model(file, file === document?.uri.fsPath ? document : undefined);
            if (model) models.push(model);
        }
        return models;
    }
}

function position(text, offset) {
    const lines = text.slice(0, offset).split('\n');
    return { line: lines.length - 1, character: lines.at(-1).length };
}

function parameterRanges(label) {
    const tokens = lex(label);
    const opening = tokens.findIndex(token => token.value === '(' && token.kind === 'punctuation');
    if (opening < 0) return [];
    const open = tokens[opening].start;
    let depth = 1, end = label.length;
    for (const token of tokens.slice(opening + 1)) {
        if (token.kind !== 'punctuation') continue;
        if (token.value === '(') depth++;
        if (token.value === ')' && --depth === 0) { end = token.start; break; }
    }
    const values = splitTopLevel(label.slice(open + 1, end));
    let next = open + 1;
    return values.map(value => {
        const start = label.indexOf(value, next);
        next = start + value.length;
        return [start, next];
    });
}

function registerNavigationProviders(vscode, extensionPath) {
    const index = new WorkspaceIndex(vscode, extensionPath);
    const selector = { language: 'ws', scheme: 'file' };
    const subscriptions = [];
    const register = (name, provider, ...triggers) => {
        if (vscode.languages[name]) subscriptions.push(vscode.languages[name](selector, provider, ...triggers));
    };
    const range = (text, start, end = start) => {
        const a = position(text, start), b = position(text, end);
        return new vscode.Range(a.line, a.character, b.line, b.character);
    };
    const location = async symbol => {
        const model = symbol.model || await index.model(symbol.file);
        return model ? new vscode.Location(vscode.Uri.file(symbol.file), range(model.text, symbol.start, symbol.end)) : undefined;
    };
    const markdown = symbol => {
        const result = new vscode.MarkdownString();
        if (symbol.signature) result.appendCodeblock(symbol.signature, 'ws');
        else result.appendCodeblock(symbol.type ? `${symbol.name}: ${symbol.type}` : symbol.name, 'ws');
        const doc = symbol.doc;
        if (doc?.description || doc?.summary) { result.appendMarkdown('\n\n'); result.appendText(doc.description || doc.summary); }
        for (const param of doc?.params || []) { result.appendMarkdown('\n\n'); result.appendText(`@param ${param.name} ${param.type || ''} ${param.description || ''}`); }
        for (const value of doc?.returns || []) { result.appendMarkdown('\n\n'); result.appendText(`@return ${value.type || ''} ${value.description || ''}`); }
        if (doc?.deprecated) { result.appendMarkdown('\n\n'); result.appendText('Deprecated'); }
        if (symbol.kind === 'module') { result.appendMarkdown('\n\n'); result.appendText(symbol.file); }
        result.isTrusted = false;
        return result;
    };
    const kind = symbol => {
        const names = { function: 'Function', method: 'Method', record: 'Struct', interface: 'Interface', enum: 'Enum', type: 'TypeParameter', field: 'Field', parameter: 'Variable', variable: 'Variable', module: 'Module' };
        return vscode.SymbolKind?.[names[symbol.kind] || 'Variable'] ?? 12;
    };
    register('registerDefinitionProvider', {
        async provideDefinition(document, pos, token) {
            const { symbol } = await index.at(document, pos, token);
            return symbol && location(symbol);
        },
    });
    register('registerHoverProvider', {
        async provideHover(document, pos, token) {
            const { symbol } = await index.at(document, pos, token);
            return symbol ? new vscode.Hover(markdown(symbol)) : undefined;
        },
    });
    register('registerDocumentSymbolProvider', {
        async provideDocumentSymbols(document, token) {
            const model = await index.model(document.uri.fsPath, document);
            if (!model || token?.isCancellationRequested) return [];
            const symbols = new Map();
            for (const symbol of model.symbols) {
                if (symbol.kind === 'parameter' || symbol.hidden) continue;
                const item = new vscode.DocumentSymbol(symbol.name, symbol.signature || symbol.type || '', kind(symbol),
                    range(model.text, symbol.rangeStart ?? symbol.start, symbol.rangeEnd ?? symbol.end), range(model.text, symbol.start, symbol.end));
                symbols.set(symbol.id, { item, symbol });
            }
            const roots = [];
            for (const { item, symbol } of symbols.values()) {
                let parent = symbols.get(symbol.parentId || symbol.owner?.id);
                if (!parent) for (let scope = symbol.scope; scope; scope = scope.parent) {
                    parent = [...symbols.values()].find(value => value.symbol !== symbol && value.symbol.bodyScope === scope);
                    if (parent) break;
                }
                if (parent) parent.item.children.push(item); else roots.push(item);
            }
            return roots;
        },
    });
    if (vscode.languages.registerWorkspaceSymbolProvider) subscriptions.push(vscode.languages.registerWorkspaceSymbolProvider({
        async provideWorkspaceSymbols(query, token) {
            const models = await index.snapshot(undefined, token);
            const result = [];
            for (const model of models) for (const symbol of model.symbols) {
                if (token?.isCancellationRequested) return [];
                if (!['function', 'method', 'record', 'interface', 'enum', 'type'].includes(symbol.kind) || !symbol.name.toLowerCase().includes(query.toLowerCase())) continue;
                result.push(new vscode.SymbolInformation(symbol.name, kind(symbol), symbol.owner?.name || path.relative(index.settings({ uri: { scheme: 'file', fsPath: model.file } })?.root || path.dirname(model.file), model.file), await location(symbol)));
                if (result.length >= 1000) return result;
            }
            return result;
        },
    }));
    register('registerSignatureHelpProvider', {
        async provideSignatureHelp(document, pos, token) {
            const model = await index.model(document.uri.fsPath, document);
            const call = model?.callAt(document.offsetAt(pos));
            if (!call) return undefined;
            let symbol = await index.resolve(call.target, model.file, token);
            if (symbol?.importedTarget) symbol = symbol.importedTarget;
            if (!symbol || (!symbol.parameters?.length && !symbol.signature && !symbol.doc?.params?.length)) return undefined;
            const result = new vscode.SignatureHelp();
            let parameters = symbol.parameters?.length ? symbol.parameters : symbol.doc?.params || [];
            const hideSelf = call.method && parameters[0]?.name === 'self';
            if (hideSelf) parameters = parameters.slice(1);
            const signature = new vscode.SignatureInformation(symbol.signature || `${symbol.name}(${parameters.map(param => param.name).join(', ')})`, markdown(symbol));
            const spans = parameterRanges(signature.label);
            signature.parameters = parameters.map((param, number) => {
                const described = symbol.doc?.params?.find(value => value.name === param.name);
                return new vscode.ParameterInformation(spans[number + (hideSelf ? 1 : 0)] || param.name, described?.description || param.description || '');
            });
            result.signatures = [signature, ...(symbol.doc?.overloads || []).map(overload => new vscode.SignatureInformation(typeof overload === 'string' ? overload : overload.type, markdown(symbol)))];
            result.activeSignature = 0;
            result.activeParameter = Math.min(call.activeParameter, Math.max(0, parameters.length - 1));
            return result;
        },
    }, '(', ',');
    register('registerCompletionItemProvider', {
        async provideCompletionItems(document, pos, token) {
            const model = await index.model(document.uri.fsPath, document);
            if (!model) return [];
            const offset = document.offsetAt(pos);
            const before = model.text.slice(0, offset);
            const annotation = /(?:^|\n)[ \t]*---@([A-Za-z]*)$/.exec(before);
            if (annotation && documentationBlocks(before).some(block => block.end === offset)) {
                return ANNOTATION_TAGS.filter(tag => tag.name.startsWith(annotation[1])).map(tag => {
                    const item = new vscode.CompletionItem(tag.name, vscode.CompletionItemKind.Keyword);
                    item.range = range(model.text, offset - annotation[1].length, offset);
                    item.documentation = tag.description;
                    return item;
                });
            }
            const importing = /\brequire\s*(?:\(\s*)?(["'])([A-Za-z0-9_.]*)$/.exec(before);
            if (importing && lex(before.slice(0, importing.index + 7)).some(value => value.start === importing.index && value.value === 'require')) {
                const typeOnly = /\btype\s+\w+\s*=\s*$/.test(before.slice(0, importing.index));
                const result = [];
                for (const sdk of index.sdk) if (sdk.name.startsWith(importing[2]) && (typeOnly || sdk.scope !== 'declarations')) {
                    if (!await index.importFile(sdk.name, model.file, typeOnly, token)) continue;
                    const item = new vscode.CompletionItem(sdk.name, vscode.CompletionItemKind.Module);
                    item.range = range(model.text, offset - importing[2].length, offset);
                    item.detail = 'WS SDK';
                    result.push(item);
                }
                const settings = index.settings(document);
                if (settings) {
                    const owner = await index.owner(model.file, settings.root);
                    const names = new Set(result.map(item => item.label));
                    const candidates = new Set();
                    for (const file of await index.files(settings.root, token)) {
                        if (!sourceFile(file) || /\.gen\.w[sd]$/.test(file)) continue;
                        for (const root of [...new Set([owner?.directory, settings.root].filter(Boolean))]) {
                            if (!inside(root, file)) continue;
                            let relative = path.relative(root, file).replace(/\.w[sd]$/, '');
                            if (relative.endsWith(path.sep + 'init')) relative = relative.slice(0, -5);
                            const name = relative.split(path.sep).join('.');
                            if (name.startsWith(importing[2]) && !names.has(name)) candidates.add(name);
                        }
                    }
                    for (const name of [...candidates].sort().slice(0, 200)) {
                        if (token?.isCancellationRequested) return [];
                        if (!await index.importFile(name, model.file, typeOnly, token)) continue;
                        const item = new vscode.CompletionItem(name, vscode.CompletionItemKind.Module);
                        item.range = range(model.text, offset - importing[2].length, offset);
                        item.detail = 'WS project source';
                        result.push(item);
                    }
                }
                return result;
            }
            let values = model.completions(offset) || [];
            const expanded = [];
            for (const value of values) {
                if (token?.isCancellationRequested) return [];
                if (value.imported && value.completion) {
                    const file = await index.importFile(value.imported, model.file, value.typeOnly, token);
                    const other = file && await index.model(file);
                    let members = other?.exports;
                    if (value.member) {
                        const resolved = await index.resolve({ ...value, completion: false }, model.file, token);
                        members = resolved?.members;
                    }
                    expanded.push(...Object.entries(members || {}).filter(([name]) => name.startsWith(value.prefix || '')).map(([name, member]) => ({ ...member, name })));
                } else expanded.push(value);
            }
            const seen = new Set();
            return expanded.filter(symbol => {
                if (!symbol?.name || seen.has(symbol.name)) return false;
                seen.add(symbol.name); return true;
            }).map(symbol => {
                const item = new vscode.CompletionItem(symbol.name, ['function', 'method'].includes(symbol.kind) ? vscode.CompletionItemKind.Function : vscode.CompletionItemKind.Variable);
                item.detail = symbol.signature || symbol.type;
                item.documentation = markdown(symbol);
                if (symbol.doc?.deprecated && vscode.CompletionItemTag) item.tags = [vscode.CompletionItemTag.Deprecated];
                return item;
            });
        },
    }, '.', ':', '@');
    register('registerReferenceProvider', {
        async provideReferences(document, pos, context, token) {
            const { symbol: target, model } = await index.at(document, pos, token);
            if (!target || !model || target.kind === 'module') return [];
            const targetId = identity(target);
            const result = [];
            const seen = new Set();
            const models = await index.snapshot(document, token);
            if (context.includeDeclaration) {
                const declaration = await location(target);
                if (declaration) { result.push(declaration); seen.add(`${target.file}:${target.start}`); }
            }
            for (const candidate of models) {
                const names = new Set([target.name]);
                for (const value of Object.values(candidate.exports || {})) if (identity(value) === targetId) names.add(value.name);
                for (const tokenValue of candidate.tokens) {
                    if (token?.isCancellationRequested) return [];
                    if (tokenValue.kind !== 'identifier' && tokenValue.kind !== 'name') continue;
                    // resolve() honors lexical bindings; equal spelling alone
                    // never establishes reference identity.
                    const raw = candidate.resolve(tokenValue.start);
                    if (!raw) continue;
                    if (!raw.imported && !names.has(tokenValue.value)) continue;
                    const found = await index.resolve(raw, candidate.file, token);
                    if (identity(found) !== targetId) continue;
                    const declaration = candidate.file === target.file && tokenValue.start === target.start;
                    if (declaration && !context.includeDeclaration) continue;
                    const key = `${candidate.file}:${tokenValue.start}`;
                    if (seen.has(key)) continue;
                    seen.add(key);
                    result.push(new vscode.Location(vscode.Uri.file(candidate.file), range(candidate.text, tokenValue.start, tokenValue.end)));
                }
            }
            return result;
        },
    });
    register('registerDocumentHighlightProvider', {
        async provideDocumentHighlights(document, pos, token) {
            const model = await index.model(document.uri.fsPath, document);
            if (!model || token?.isCancellationRequested) return [];
            return model.references(document.offsetAt(pos)).map(value => new vscode.DocumentHighlight(range(model.text, value.start, value.end), value.declaration ? vscode.DocumentHighlightKind.Write : vscode.DocumentHighlightKind.Read));
        },
    });
    const event = (name, handler) => { if (vscode.workspace[name]) subscriptions.push(vscode.workspace[name](handler)); };
    event('onDidChangeTextDocument', value => index.invalidate(value.document.uri.fsPath));
    event('onDidCloseTextDocument', document => index.invalidate(document.uri.fsPath));
    event('onDidChangeConfiguration', value => { if (value.affectsConfiguration('wsLanguage')) index.invalidate(); });
    event('onDidChangeWorkspaceFolders', () => index.invalidate());
    for (const name of ['onDidCreateFiles', 'onDidDeleteFiles', 'onDidRenameFiles']) event(name, () => index.invalidate());
    if (vscode.workspace.createFileSystemWatcher) {
        const watcher = vscode.workspace.createFileSystemWatcher('**/*.{ws,wd}');
        for (const name of ['onDidCreate', 'onDidChange', 'onDidDelete']) subscriptions.push(watcher[name](uri => index.invalidate(uri.fsPath)));
        subscriptions.push(watcher);
    }
    return [{ dispose() { index.disposed = true; index.invalidate(); for (const subscription of subscriptions) subscription.dispose(); } }];
}

module.exports = { WorkspaceIndex, registerNavigationProviders, modulePath, position, MAX_FILES, MAX_FILE_BYTES, MAX_INDEX_BYTES };

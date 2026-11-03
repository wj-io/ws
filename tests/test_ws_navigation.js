'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs/promises');
const os = require('node:os');
const path = require('node:path');
const { WorkspaceIndex, registerNavigationProviders, modulePath } = require('../extensions/ws-language/navigation');

function document(file, source) {
    return {
        uri: { scheme: 'file', fsPath: file }, languageId: 'ws', isClosed: false, isDirty: true,
        getText() { return source; },
        offsetAt(pos) { return source.split('\n').slice(0, pos.line).reduce((sum, line) => sum + line.length + 1, 0) + pos.character; },
        positionAt(offset) { const lines = source.slice(0, offset).split('\n'); return { line: lines.length - 1, character: lines.at(-1).length }; },
        setText(value) { source = value; },
    };
}

function mock(root, settings = {}) {
    const providers = {};
    const events = {};
    const dispose = () => ({ dispose() {} });
    const folder = { uri: { fsPath: root, scheme: 'file' }, name: 'project' };
    class Range {
        constructor(a, b, c, d) { this.start = { line: a, character: b }; this.end = { line: c, character: d }; }
    }
    class MarkdownString {
        constructor() { this.value = ''; }
        appendCodeblock(code) { this.value += code; return this; }
        appendMarkdown(text) { this.value += text; return this; }
        appendText(text) { this.value += text; return this; }
    }
    class DocumentSymbol {
        constructor(name, detail, kind, range, selectionRange) { Object.assign(this, { name, detail, kind, range, selectionRange, children: [] }); }
    }
    const vscode = {
        Range, MarkdownString, DocumentSymbol,
        Location: class { constructor(uri, range) { Object.assign(this, { uri, range }); } },
        Hover: class { constructor(contents) { this.contents = contents; } },
        SymbolInformation: class { constructor(name, kind, containerName, location) { Object.assign(this, { name, kind, containerName, location }); } },
        CompletionItem: class { constructor(label, kind) { Object.assign(this, { label, kind }); } },
        SignatureHelp: class {},
        SignatureInformation: class { constructor(label, documentation) { Object.assign(this, { label, documentation }); } },
        ParameterInformation: class { constructor(label, documentation) { Object.assign(this, { label, documentation }); } },
        DocumentHighlight: class { constructor(range, kind) { Object.assign(this, { range, kind }); } },
        SymbolKind: { Function: 12, Method: 6, Struct: 23, Variable: 13 },
        CompletionItemKind: { Function: 2, Variable: 5, Module: 9, Keyword: 13 },
        DocumentHighlightKind: { Read: 1, Write: 2 },
        CompletionItemTag: { Deprecated: 1 },
        Uri: { file: fsPath => ({ fsPath, scheme: 'file' }) },
        workspace: {
            isTrusted: true, textDocuments: [], workspaceFolders: [folder],
            getWorkspaceFolder: () => folder,
            getConfiguration: () => ({ get: (key, fallback) => settings[key] ?? fallback }),
            onDidChangeTextDocument: handler => { events.change = handler; return dispose(); },
            onDidChangeConfiguration: handler => { events.configuration = handler; return dispose(); },
        },
        languages: {},
    };
    const names = { Definition: 'definition', Hover: 'hover', DocumentSymbol: 'outline', SignatureHelp: 'signature', CompletionItem: 'completion', Reference: 'references', DocumentHighlight: 'highlight' };
    for (const [name, key] of Object.entries(names)) vscode.languages[`register${name}Provider`] = (_selector, provider) => { providers[key] = provider; return dispose(); };
    vscode.languages.registerWorkspaceSymbolProvider = provider => { providers.workspace = provider; return dispose(); };
    return { vscode, providers, events };
}

async function fixture(t, settings = {}) {
    const root = await fs.realpath(await fs.mkdtemp(path.join(os.tmpdir(), 'ws-navigation-')));
    t.after(() => fs.rm(root, { recursive: true, force: true }));
    const write = async (file, text) => { const target = path.join(root, file); await fs.mkdir(path.dirname(target), { recursive: true }); await fs.writeFile(target, text); return target; };
    await write('package.wd', 'return {public=true}\n');
    await write('app/package.wd', 'return {module="app"}\n');
    await write('other/package.wd', 'return {module="other"}\n');
    const mocked = mock(root, settings);
    const subscriptions = registerNavigationProviders(mocked.vscode, root);
    t.after(() => subscriptions.forEach(item => item.dispose()));
    return { root, write, ...mocked };
}

test('definition, peek, hover, signature and member completion resolve real project exports', async t => {
    const { root, write, vscode, providers } = await fixture(t);
    const helper = await write('maths.ws', '---Adds two values.\n---@param a integer First value\n---@param b integer Second value\n---@return integer Sum\nlocal function add(a: integer, b: integer): integer\n return a+b\nend\nreturn {sum=add}\n');
    const source = 'local helper = require("maths")\nlocal value = helper.sum(2, 3)\nhelper.';
    const doc = document(path.join(root, 'app/main.ws'), source);
    vscode.workspace.textDocuments.push(doc);
    const pos = doc.positionAt(source.indexOf('sum') + 1);
    const definition = await providers.definition.provideDefinition(doc, pos);
    assert.equal(definition.uri.fsPath, helper);
    assert.equal(definition.range.start.line, 4);
    const hover = await providers.hover.provideHover(doc, pos);
    assert.match(hover.contents.value, /Adds two values/);
    assert.match(hover.contents.value, /First value/);
    assert.equal(hover.contents.isTrusted, false);
    const items = await providers.completion.provideCompletionItems(doc, doc.positionAt(source.length));
    assert(items.some(item => item.label === 'sum'));
    const help = await providers.signature.provideSignatureHelp(doc, doc.positionAt(source.indexOf('3)') + 1));
    assert.equal(help.activeParameter, 1);
    assert.equal(help.signatures[0].parameters.length, 2);
    assert.match(help.signatures[0].parameters[1].documentation, /Second value/);
    const imported = await providers.definition.provideDefinition(doc, doc.positionAt(source.indexOf('maths') + 1));
    assert.equal(imported.uri.fsPath, helper);
    const importing = document(doc.uri.fsPath, 'local helper=require("ma');
    const modules = await providers.completion.provideCompletionItems(importing, importing.positionAt(importing.getText().length));
    assert(modules.some(item => item.label === 'maths'));
});

test('lexical navigation uses unsaved text and never binds equally named shadowed functions', async t => {
    const { root, vscode, providers, events } = await fixture(t);
    const source = 'local function work(): integer return 1 end\nwork()\ndo\n local function work(): integer return 2 end\n work()\nend\nwork()\n';
    const doc = document(path.join(root, 'app/main.ws'), source);
    vscode.workspace.textDocuments.push(doc);
    const inner = await providers.definition.provideDefinition(doc, doc.positionAt(source.lastIndexOf(' work()') + 2));
    assert.equal(inner.range.start.line, 3);
    const outer = await providers.definition.provideDefinition(doc, doc.positionAt(source.lastIndexOf('work()') + 1));
    assert.equal(outer.range.start.line, 0);
    const references = await providers.references.provideReferences(doc, doc.positionAt(source.lastIndexOf('work()') + 1), { includeDeclaration: false });
    assert.deepEqual(references.map(item => item.range.start.line), [1, 6]);
    doc.setText('local function fresh(): integer return 3 end\nfresh()');
    events.change({ document: doc });
    const updated = await providers.definition.provideDefinition(doc, doc.positionAt(doc.getText().lastIndexOf('fresh') + 1));
    assert.equal(updated.range.start.line, 0);
    const outline = await providers.outline.provideDocumentSymbols(doc);
    assert(outline.some(item => item.name === 'fresh'));
    assert(!outline.some(item => item.name === 'work'));
});

test('workspace symbols and references include open imports and canonical exported function identities', async t => {
    const { root, write, vscode, providers } = await fixture(t);
    const helperText = 'local function implementation(x: integer): integer return x end\nreturn {public_name=implementation}\n';
    const helper = await write('utils.ws', helperText);
    const doc = document(path.join(root, 'app/entry.ws'), 'local u=require("utils")\nu.public_name(1)');
    vscode.workspace.textDocuments.push(doc);
    const modelDoc = document(helper, helperText);
    const refs = await providers.references.provideReferences(modelDoc, modelDoc.positionAt(helperText.indexOf('implementation')), { includeDeclaration: false });
    assert(refs.some(item => item.uri.fsPath === doc.uri.fsPath && item.range.start.line === 1));
    const symbols = await providers.workspace.provideWorkspaceSymbols('implementation');
    assert(symbols.some(item => item.name === 'implementation' && item.location.uri.fsPath === helper));
    const cancelled = await providers.workspace.provideWorkspaceSymbols('', { isCancellationRequested: true });
    assert.deepEqual(cancelled, []);
});

test('import navigation honors package ownership, ambiguity, roles and declaration-only files', async t => {
    const { root, write, vscode } = await fixture(t);
    await write('other/private.ws', 'return {}');
    await write('shared.ws', 'return {}');
    await write('app/shared.ws', 'return {}');
    await write('only.wd', 'local record Only\nend\nreturn Only');
    await write('tools.gen.ws', 'return {}');
    await write('helper.test.ws', 'return {}');
    const index = new WorkspaceIndex(vscode, root);
    const from = path.join(root, 'app/main.ws');
    assert.equal(await index.importFile('other.private', from), undefined);
    assert.equal(await index.importFile('shared', from), undefined);
    assert.equal(await index.importFile('only', from), undefined);
    assert.equal(await index.importFile('only', from, true), path.join(root, 'only.wd'));
    assert.equal(await index.importFile('tools.gen', from), undefined);
    assert.equal(await index.importFile('helper.test', from), undefined);
    assert.equal(await index.importFile('package', from, true), undefined);
    assert.equal(modulePath('helper.test'), 'helper.test');
    assert.equal(modulePath('../escape'), undefined);
});

test('SDK and type-imported userdata methods navigate to exact WD names and show documented parameters', async t => {
    const { root, write } = await fixture(t);
    await write('sdk/ws/types.wd', 'local record Types\n record Stream\n  ---Read bytes.\n  ---@param count integer Number of bytes\n  read: function(self: Stream, count: integer): string\n end\nend\nreturn Types');
    await write('sdk/ws/io.wd', 'local type T=require("ws.types")\nlocal record Io\n open: function(): T.Stream\nend\nreturn Io');
    await write('sdk/index.json', JSON.stringify({ modules: [{ name: 'ws.types', path: 'ws/types.wd', scope: 'declarations', apis: [] }, { name: 'ws.io', path: 'ws/io.wd', apis: [] }] }));
    const { vscode, providers } = mock(root);
    const subscriptions = registerNavigationProviders(vscode, root);
    t.after(() => subscriptions.forEach(item => item.dispose()));
    const source = 'local type T=require("ws.types")\nlocal function consume(stream: T.Stream)\n return stream:read(3)\nend';
    const doc = document(path.join(root, 'app/main.ws'), source);
    const definition = await providers.definition.provideDefinition(doc, doc.positionAt(source.indexOf('read(3') + 1));
    assert.equal(definition.uri.fsPath, path.join(root, 'sdk/ws/types.wd'));
    assert.equal(definition.range.start.line, 4);
    assert.equal(definition.range.start.character, 2);
    const help = await providers.signature.provideSignatureHelp(doc, doc.positionAt(source.indexOf('3)') + 1));
    assert.equal(help.signatures[0].parameters.length, 1);
    assert.match(help.signatures[0].parameters[0].documentation, /Number of bytes/);
});

test('annotation tags complete only in actual documentation comments and source-like strings are ignored', async t => {
    const { root, providers } = await fixture(t);
    const source = '---@pa';
    const doc = document(path.join(root, 'app/doc.ws'), source);
    const values = await providers.completion.provideCompletionItems(doc, doc.positionAt(source.length));
    assert(values.some(item => item.label === 'param'));
    const fake = document(path.join(root, 'app/fake.ws'), 'local s=[=[\n---@pa');
    const other = await providers.completion.provideCompletionItems(fake, fake.positionAt(fake.getText().length));
    assert(!other.some(item => item.label === 'param'));
});

test('generator profiles and open symlink documents cannot bypass static import rules', async t => {
    const { root, write } = await fixture(t);
    await write('sdk/private/lib.wd', 'local record Lib\nend\nreturn Lib');
    await write('sdk/index.json', JSON.stringify({ modules: [{ name: 'private.lib', path: 'private/lib.wd', profiles: ['server'], apis: [] }] }));
    const { vscode } = mock(root);
    const index = new WorkspaceIndex(vscode, root);
    assert.equal(await index.importFile('private.lib', path.join(root, 'app/make.gen.ws')), undefined);
    assert.equal(await index.importFile('private.lib', path.join(root, 'app/main.ws')), path.join(root, 'sdk/private/lib.wd'));
    const outside = await fs.realpath(await fs.mkdtemp(path.join(os.tmpdir(), 'ws-navigation-outside-')));
    t.after(() => fs.rm(outside, { recursive: true, force: true }));
    await fs.writeFile(path.join(outside, 'package.wd'), 'return {module="app"}');
    await fs.writeFile(path.join(outside, 'helper.ws'), 'return {}');
    await fs.symlink(outside, path.join(root, 'app/link'));
    vscode.workspace.textDocuments.push(document(path.join(root, 'app/link/helper.ws'), 'return {}'));
    index.invalidate();
    assert.equal(await index.importFile('link.helper', path.join(root, 'app/main.ws')), undefined);
});

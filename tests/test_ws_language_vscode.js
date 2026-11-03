'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs/promises');
const { existsSync } = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { EventEmitter } = require('node:events');
const { PassThrough } = require('node:stream');
const { spawn } = require('node:child_process');
const { invocation, parseResult, runCompiler, defaultWorkspaceBinary, hostBuildPlatform, MAX_OUTPUT } = require('../extensions/ws-language/compiler');
const { createController, utf16Column } = require('../extensions/ws-language/controller');
const { registerSdkProviders, normalizeIndex, maskLiterals, imports, aliasModule, sdkDirectory } = require('../extensions/ws-language/sdk');
const { createWsDebugger, launchSettings } = require('../extensions/ws-language/debugger');

const response = (success = true, diagnostics = []) => ({ schema_version: 1, column_encoding: 'utf8', success, diagnostics });

function fakeChild() {
    const child = new EventEmitter();
    child.stdout = new PassThrough();
    child.stderr = new PassThrough();
    child.signals = [];
    child.kill = signal => { child.signals.push(signal); setImmediate(() => child.emit('close', null, signal)); return true; };
    return child;
}

function deferred() {
    let resolve;
    let reject;
    const promise = new Promise((yes, no) => { resolve = yes; reject = no; });
    return { promise, resolve, reject };
}

function document(file, text) {
    return {
        languageId: 'ws', uri: { scheme: 'file', fsPath: file }, isDirty: false, isClosed: false,
        async save() { this.isDirty = false; return true; },
        getText(range) { return range ? text.slice(this.offsetAt(range.start), this.offsetAt(range.end)) : text; },
        offsetAt(position) { const lines = text.split('\n'); return lines.slice(0, position.line).reduce((sum, line) => sum + line.length + 1, 0) + position.character; },
        positionAt(offset) { const lines = text.slice(0, offset).split('\n'); return { line: lines.length - 1, character: lines.at(-1).length }; },
    };
}

function mockVscode(directory, settings = {}) {
    const commands = new Map();
    const events = {};
    const providers = {};
    const collection = new Map();
    const output = [];
    const errors = [];
    const disposable = () => ({ dispose() {} });
    const event = name => callback => { events[name] = callback; return disposable(); };
    const folder = { uri: { fsPath: directory, scheme: 'file' }, name: 'sample' };
    class Position { constructor(line, character) { this.line = line; this.character = character; } }
    class Range {
        constructor(a, b, c, d) {
            this.start = typeof a === 'number' ? new Position(a, b) : a;
            this.end = typeof a === 'number' ? new Position(c, d) : b;
        }
    }
    const vscode = {
        workspace: {
            isTrusted: true, workspaceFolders: [folder], textDocuments: [],
            getWorkspaceFolder: () => folder,
            getConfiguration: () => ({ get: (key, fallback) => settings[key] ?? fallback }),
            saveAll: async () => true,
            onDidSaveTextDocument: event('save'), onDidOpenTextDocument: event('open'),
            onDidChangeTextDocument: event('change'), onDidCloseTextDocument: event('close'),
            onDidChangeConfiguration: event('configuration'),
        },
        window: {
            createOutputChannel: () => ({ appendLine: line => output.push(line), append: text => output.push(text), show() {}, dispose() {} }),
            showErrorMessage: async message => { errors.push(message); },
            showQuickPick: async items => items[0],
        },
        commands: { registerCommand: (name, callback) => { commands.set(name, callback); return disposable(); } },
        Uri: { file: fsPath => ({ fsPath, scheme: 'file' }) },
        Position, Range,
        Diagnostic: class { constructor(range, message, severity) { Object.assign(this, { range, message, severity }); } },
        DiagnosticSeverity: { Error: 0, Warning: 1, Information: 2 },
        CompletionItemKind: { Module: 9, Function: 2, Value: 12 },
        CompletionItem: class { constructor(label, kind) { Object.assign(this, { label, kind }); } },
        MarkdownString: class {
            constructor() { this.value = ''; }
            appendCodeblock(text) { this.value += text; return this; }
            appendMarkdown(text) { this.value += text; return this; }
            appendText(text) { this.value += text; return this; }
        },
        Hover: class { constructor(contents) { this.contents = contents; } },
        Location: class { constructor(uri, range) { Object.assign(this, { uri, range }); } },
        languages: {
            createDiagnosticCollection: () => ({ set: (uri, values) => collection.set(uri.fsPath, values), clear: () => collection.clear(), dispose() {} }),
            registerCompletionItemProvider: (_selector, provider) => { providers.completion = provider; return disposable(); },
            registerHoverProvider: (_selector, provider) => { providers.hover = provider; return disposable(); },
            registerDefinitionProvider: (_selector, provider) => { providers.definition = provider; return disposable(); },
        },
    };
    return { vscode, commands, events, providers, collection, output, errors };
}

test('compiler invocation uses argv without shell and contains project/file paths', () => {
    const root = path.resolve('/tmp/WS workspace; $(touch ignored)');
    const file = path.join(root, 'a;unsafe.ws');
    const call = invocation({ command: 'check', project: root, file, executable: './custom/bin/ws' });
    assert.equal(call.executable, path.join(root, 'custom/bin/ws'));
    assert.equal(call.options.shell, false);
    assert.deepEqual(call.args, ['check', '--json', '--project', root, file]);
    assert.deepEqual(invocation({ command: 'build', project: root, output: 'compiled' }).args.slice(-2), ['--out', path.join(root, 'compiled')]);
    assert(invocation({ command: 'check', project: root, file, profile: 'test' }).args.includes('--test'));
    assert.throws(() => invocation({ command: 'check', project: root, profile: 'unknown' }), /profile/);
    assert.throws(() => invocation({ command: 'check', project: root, file: '/tmp/elsewhere.ws' }), /inside/);
    assert.throws(() => invocation({ command: 'sh', project: root }), /Unsupported/);
    assert(invocation({ command: 'check', project: root, file, profile: 'gen' }).args.includes('--gen'));
    assert(invocation({ command: 'check', project: root, file, profile: 'script' }).args.includes('--script'));
    const gen = invocation({ command: 'gen', project: root, file, genMode: 'check', generatorTimeoutMs: 1500, generatorMemoryMb: 32 });
    assert.deepEqual(gen.args, ['gen', '--json', '--project', root, '--check', '--timeout-ms', '1500', '--memory-mb', '32', '--path', file]);
});

test('native workspace executable selection follows host platform and preserves explicit overrides', () => {
    const root = path.resolve('/tmp/ws workspace; $(ignored)');
    for (const [platform, architecture, expected] of [
        ['darwin', 'arm64', 'macos-arm64'], ['linux', 'x64', 'linux-x86_64'],
        ['linux', 'arm64', 'linux-arm64'], ['linux', 'aarch64', 'linux-arm64'],
        ['darwin', 'x64', 'macos-x86_64'], ['linux', 'amd64', 'linux-x86_64'],
    ]) {
        assert.equal(hostBuildPlatform(platform, architecture), expected);
        assert.equal(defaultWorkspaceBinary(root, platform, architecture), path.join(root, 'build', expected, 'bin/ws'));
    }
    assert.throws(() => hostBuildPlatform('win32', 'x64'), /explicit/);
    assert.throws(() => hostBuildPlatform('linux', '../arm64'), /explicit/);
    assert.throws(() => hostBuildPlatform('__proto__', 'x64'), /explicit/);
    assert.throws(() => defaultWorkspaceBinary('relative'), /absolute/);
    const mock = mockVscode(root);
    const controller = createController(mock.vscode, () => { throw new Error('path selection must not spawn'); });
    try {
        assert.equal(mock.commands.get('wsLanguage.defaultExecutable')(), defaultWorkspaceBinary(root));
        assert.equal(launchSettings(mock.vscode, mock.vscode.workspace.workspaceFolders[0], { wsProgram: 'runtime.ws', wsExecutable: '/explicit/custom/bin/ws' }).executable, '/explicit/custom/bin/ws');
        const sibling = { name: 'Server', uri: { scheme: 'file', fsPath: path.join(root, 'server') } };
        mock.vscode.workspace.workspaceFolders.push(sibling);
        assert.equal(mock.commands.get('wsLanguage.defaultExecutable')({ wsProgram: '${workspaceFolder:Server}/runtime.ws' }), defaultWorkspaceBinary(sibling.uri.fsPath));
        assert.throws(() => mock.commands.get('wsLanguage.defaultExecutable')({ wsProgram: '${workspaceFolder}/runtime.ws' }), /multi-root/);
        mock.vscode.workspace.isTrusted = false;
        assert.throws(() => mock.commands.get('wsLanguage.defaultExecutable')(), /Trust/);
    } finally { controller.dispose(); }
});

test('WS language associates implementation and canonical .wd declarations; checking declarations never invokes build', async () => {
    const manifest = JSON.parse(await fs.readFile(path.join(__dirname, '../extensions/ws-language/package.json'), 'utf8'));
    const language = manifest.contributes.languages.find(value => value.id === 'ws');
    assert.deepEqual(language.extensions, ['.ws', '.wd']);
    const directory = await fs.realpath(await fs.mkdtemp(path.join(os.tmpdir(), 'ws-wd-editor-')));
    const file = path.join(directory, 'contracts.wd');
    await fs.writeFile(file, 'local record Contract\n    count: integer\nend\nreturn Contract\n');
    const mock = mockVscode(directory);
    const doc = document(file, await fs.readFile(file, 'utf8'));
    doc.isDirty = true;
    mock.vscode.window.activeTextEditor = { document: doc };
    const calls = [];
    const controller = createController(mock.vscode, settings => {
        calls.push(invocation(settings));
        return { cancel() {}, promise: Promise.resolve({ result: response(), stderr: '' }) };
    });
    try {
        const result = await controller.check();
        assert.equal(result.success, true);
        assert.equal(doc.isDirty, false);
        assert.deepEqual(calls[0].args, ['check', '--json', '--project', directory, file]);
        assert(!mock.errors.length);
    } finally { controller.dispose(); await fs.rm(directory, { recursive: true, force: true }); }
});

test('diagnostic protocol rejects malformed positions and inconsistent statuses', () => {
    const root = path.resolve('/tmp/project');
    const diagnostic = { file: 'main.ws', line: 1, column: 2, severity: 'error', code: 'TYPE_ERROR', message: 'expected string' };
    assert.equal(parseResult(JSON.stringify(response(false, [diagnostic])), 1, root).diagnostics[0].file, path.join(root, 'main.ws'));
    assert.throws(() => parseResult('not json', 0, root), /valid JSON/);
    assert.throws(() => parseResult(JSON.stringify(response(false)), 0, root), /inconsistent/);
    assert.throws(() => parseResult(JSON.stringify(response(false, [{ ...diagnostic, line: -1 }])), 1, root), /Invalid/);
    assert.throws(() => parseResult(JSON.stringify(response(false, [{ ...diagnostic, file: '../secret.ws' }])), 1, root), /out-of-project/);
});

test('compiler runner handles split output, cancellation, limits and timeout', async () => {
    const settings = { command: 'check', project: path.resolve('/tmp/project'), file: '/tmp/project/main.ws' };
    const child = fakeChild();
    const request = runCompiler(settings, () => child);
    const json = JSON.stringify(response());
    child.stdout.write(json.slice(0, 8)); child.stdout.write(json.slice(8)); child.emit('close', 0, null);
    assert.equal((await request.promise).result.success, true);
    const cancelled = fakeChild();
    const a = runCompiler(settings, () => cancelled);
    a.cancel(); await assert.rejects(a.promise, error => error.cancelled);
    assert.deepEqual(cancelled.signals, ['SIGTERM']);
    const oversized = fakeChild();
    const b = runCompiler(settings, () => oversized);
    oversized.stdout.write('x'.repeat(MAX_OUTPUT + 1));
    await assert.rejects(b.promise, /exceeds/);
    const failed = fakeChild();
    const failure = runCompiler(settings, () => failed);
    failed.stdout.write(JSON.stringify(response(false, [{ code: 'COMPILER_FAILURE', message: 'entry is outside the project' }])));
    failed.emit('close', 2, null);
    await assert.rejects(failure.promise, /COMPILER_FAILURE: entry is outside/);
    const timeout = fakeChild();
    const c = runCompiler({ ...settings, timeoutMs: 5 }, () => timeout);
    // Keep the test alive while the runner's intentionally unref'ed timer fires.
    const keepAlive = setTimeout(() => {}, 100);
    await assert.rejects(c.promise, /timed out/);
    clearTimeout(keepAlive);
});

test('UTF-8 byte positions become UTF-16 positions after Chinese and emoji', () => {
    assert.equal(utf16Column('local s = "中😀"; bad()', 1, Buffer.byteLength('local s = "中😀"; ') + 1), 'local s = "中😀"; '.length);
});

test('virtual SDK diagnostics map to real declarations and reject missing or escaped paths', async () => {
    const directory = await fs.realpath(await fs.mkdtemp(path.join(os.tmpdir(), 'ws-sdk-diagnostic-')));
    const sdk = path.join(directory, 'extension/sdk');
    const declaration = path.join(sdk, 'ws/module.wd');
    await fs.mkdir(path.dirname(declaration), { recursive: true });
    await fs.writeFile(declaration, 'local record Module\nend\nreturn Module\n');
    await fs.writeFile(path.join(sdk, 'index.json'), JSON.stringify({ modules: [{ name: 'ws.module', path: 'ws/module.wd' }] }));
    await fs.writeFile(path.join(directory, 'outside.wd'), 'return {}\n');
    const diagnostic = { file: '@sdk/ws/module.wd', line: 1, column: 1, severity: 'error', message: 'SDK mismatch' };
    const parse = file => parseResult(JSON.stringify(response(false, [{ ...diagnostic, file }])), 1, directory, sdk);
    try {
        assert.equal(parse(diagnostic.file).diagnostics[0].file, declaration);
        for (const invalid of ['@sdk/ws/../outside.wd', '@sdk//ws/module.wd', '@sdk/ws/./module.wd', '@sdk/ws\\module.wd', '@sdk//absolute.wd', '@other/ws/module.wd']) {
            assert.throws(() => parse(invalid), /SDK|virtual/);
        }
        assert.throws(() => parse('@sdk/ws/module.d.ws'), /unsafe/);
        assert.throws(() => parse('@sdk/ws/missing.wd'), /unavailable/);
        assert.throws(() => parseResult(JSON.stringify(response(false, [diagnostic])), 1, directory), /unresolved/);
        await fs.symlink(path.join(directory, 'outside.wd'), path.join(sdk, 'ws/escape.wd'));
        assert.throws(() => parse('@sdk/ws/escape.wd'), /unavailable/);

        const mock = mockVscode(directory);
        const doc = document(path.join(directory, 'main.ws'), 'return {}\n');
        mock.vscode.window.activeTextEditor = { document: doc };
        const controller = createController(mock.vscode, settings => {
            const child = fakeChild();
            const request = runCompiler(settings, () => child);
            setImmediate(() => { child.stdout.write(JSON.stringify(response(false, [diagnostic]))); child.emit('close', 1, null); });
            return request;
        }, sdk);
        try {
            await controller.check();
            assert.equal(mock.collection.get(declaration)[0].message, 'SDK mismatch');
            assert(!mock.collection.has(path.join(directory, '@sdk/ws/module.wd')));
        } finally { controller.dispose(); }
    } finally { await fs.rm(directory, { recursive: true, force: true }); }
});

test('editor cancels old checks, ignores stale results, clears dirty diagnostics and gates trust', async () => {
    const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'ws-language-'));
    const file = path.join(directory, 'main.ws');
    await fs.writeFile(file, 'local value: string = 1\n');
    const mock = mockVscode(directory);
    const doc = document(file, await fs.readFile(file, 'utf8'));
    mock.vscode.window.activeTextEditor = { document: doc };
    const requests = [];
    const controller = createController(mock.vscode, settings => {
        const request = { ...deferred(), settings, cancelled: false, cancel() { this.cancelled = true; } };
        requests.push(request); return request;
    });
    try {
        const first = controller.check();
        assert.equal(requests.length, 1);
        doc.isDirty = true;
        mock.events.change({ document: doc });
        assert.equal(requests[0].cancelled, true);
        doc.isDirty = false;
        const second = controller.check();
        assert.equal(requests.length, 2);
        const diagnostic = { file, line: 1, column: 7, severity: 'error', message: 'new diagnostic' };
        requests[1].resolve({ result: response(false, [diagnostic]), stderr: '' });
        await second;
        assert.equal(mock.collection.get(file)[0].message, 'new diagnostic');
        requests[0].resolve({ result: response(false, [{ ...diagnostic, message: 'stale' }]), stderr: '' });
        await first;
        assert.equal(mock.collection.get(file)[0].message, 'new diagnostic');
        doc.isDirty = true; mock.events.change({ document: doc });
        assert.equal(mock.collection.size, 0);
        mock.vscode.workspace.isTrusted = false;
        await controller.check(); await controller.build();
        assert.equal(requests.length, 2);
        assert(mock.errors.every(value => value.includes('Trust this workspace')));
    } finally { controller.dispose(); await fs.rm(directory, { recursive: true, force: true }); }
});

test('saved-file checks debounce and dirty documents are not checked from stale disk', async () => {
    const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'ws-language-'));
    const doc = document(path.join(directory, 'main.ws'), '');
    const mock = mockVscode(directory, { debounceMs: 100 });
    let count = 0;
    const controller = createController(mock.vscode, () => { count++; return { cancel() {}, promise: Promise.resolve({ result: response(), stderr: '' }) }; });
    try {
        mock.events.save(doc); mock.events.save(doc);
        await new Promise(resolve => setTimeout(resolve, 130));
        assert.equal(count, 1);
        doc.isDirty = true; mock.events.save(doc);
        await new Promise(resolve => setTimeout(resolve, 130));
        assert.equal(count, 1);
    } finally { controller.dispose(); await fs.rm(directory, { recursive: true, force: true }); }
});

test('generator save checks never execute; explicit current run can be stopped and ordinary build stays server profile', async () => {
    const directory = await fs.realpath(await fs.mkdtemp(path.join(os.tmpdir(), 'ws-gen-editor-')));
    const mock = mockVscode(directory, { debounceMs: 100 });
    const doc = document(path.join(directory, 'schema.gen.ws'), 'print("GEN")\n');
    mock.vscode.window.activeTextEditor = { document: doc };
    const calls = [];
    let generation;
    const controller = createController(mock.vscode, settings => {
        calls.push(settings);
        if (settings.command !== 'gen') return { cancel() {}, promise: Promise.resolve({ result: response(), stderr: '' }) };
        generation = { ...deferred(), cancel() { this.cancelled = true; this.reject(Object.assign(new Error('cancelled'), { cancelled: true })); } };
        return generation;
    });
    try {
        mock.events.save(doc);
        await new Promise(resolve => setTimeout(resolve, 130));
        assert.equal(calls.length, 1);
        assert.equal(calls[0].command, 'check');
        assert.equal(calls[0].profile, 'gen');
        const running = mock.commands.get('wsLanguage.runCurrentGenerator')();
        await new Promise(resolve => setImmediate(resolve));
        assert.equal(calls[1].command, 'gen');
        assert.equal(calls[1].genMode, 'run');
        assert.equal(calls[1].file, doc.uri.fsPath);
        mock.commands.get('wsLanguage.stopGenerator')();
        await running;
        assert.equal(generation.cancelled, true);
        await controller.build();
        assert.equal(calls.at(-1).command, 'build');
        assert.equal(calls.at(-1).profile, 'server');
        assert.equal(mock.errors.length, 0);
    } finally { controller.dispose(); await fs.rm(directory, { recursive: true, force: true }); }
});

test('generator picker discovers via JSON before explicitly running the selected path', async () => {
    const directory = path.resolve('/tmp/ws-generator-picker');
    const mock = mockVscode(directory);
    const calls = [];
    const controller = createController(mock.vscode, settings => {
        calls.push(settings);
        return { cancel() {}, promise: Promise.resolve({ result: { ...response(), entries: [
            { entry: 'app/main.ws', module: 'app', kind: 'directive', line: 2, status: settings.genMode === 'list' ? 'SELECTED' : 'PASSED', stdout: 'OK' },
            { entry: 'app/main.ws', module: 'app', kind: 'directive', line: 5, status: settings.genMode === 'list' ? 'SELECTED' : 'PASSED', stdout: 'OK' },
        ] }, stderr: '' }) };
    });
    mock.vscode.window.showQuickPick = async items => { assert.equal(items.length, 1); assert.match(items[0].detail, /2 generation/); return items[0]; };
    try {
        const result = await mock.commands.get('wsLanguage.runGenerator')();
        assert.equal(result.success, true);
        assert.deepEqual(calls.map(call => call.genMode), ['list', 'run']);
        assert.equal(calls[1].file, path.join(directory, 'app/main.ws'));
    } finally { controller.dispose(); }
});

test('explicit script profile supports standalone checks and canonical directive snippets/highlighting', async () => {
    const directory = path.resolve('/tmp/ws-script-profile');
    const mock = mockVscode(directory, { profile: 'script' });
    mock.vscode.window.activeTextEditor = { document: document(path.join(directory, 'tool.gen.ws'), 'io.write("OK")') };
    const calls = [];
    const controller = createController(mock.vscode, settings => { calls.push(settings); return { cancel() {}, promise: Promise.resolve({ result: response(), stderr: '' }) }; });
    try {
        await controller.check(); await controller.build();
        assert(calls.every(call => call.profile === 'script'));
        const manifest = JSON.parse(await fs.readFile(path.join(__dirname, '../extensions/ws-language/package.json'), 'utf8'));
        assert(manifest.contributes.configuration.properties['wsLanguage.profile'].enum.includes('script'));
        const snippets = JSON.parse(await fs.readFile(path.join(__dirname, '../extensions/ws-language/snippets.json'), 'utf8'));
        assert(snippets['Generation directive'].body.startsWith('--ws:gen '));
        const grammar = JSON.parse(await fs.readFile(path.join(__dirname, '../extensions/ws-language/syntaxes/ws.tmLanguage.json'), 'utf8'));
        const pattern = new RegExp(grammar.repository['ws-generation-directive'].patterns[0].match);
        assert(pattern.test('--ws:gen ws run tool.ws'));
        assert(!pattern.test('//ws:gen ws run tool.ws'));
        assert(!pattern.test('--ws:generate ws run tool.ws'));
    } finally { controller.dispose(); }
});

test('SDK suggestions and navigation use bundled declarations and avoid ambiguous alias shadowing', async () => {
    const directory = await fs.realpath(await fs.mkdtemp(path.join(os.tmpdir(), 'ws-language-sdk-')));
    await fs.mkdir(path.join(directory, 'sdk/ws'), { recursive: true });
    await fs.writeFile(path.join(directory, 'sdk/ws/module.wd'), 'local record Module\n    sleep: function(ms: integer)\nend\nreturn Module\n');
    await fs.writeFile(path.join(directory, 'sdk/ws/types.wd'), 'local record Types\nend\nreturn Types\n');
    await fs.writeFile(path.join(directory, 'sdk/index.json'), JSON.stringify({ modules: [
        { name: 'ws.module', path: 'ws/module.wd', apis: [{ name: 'module.sleep', signature: 'module.sleep(ms: integer)', summary: 'Yield for milliseconds', line: 2 }] },
        { name: 'ws.types', path: 'ws/types.wd', scope: 'declarations', apis: [] },
    ] }));
    const mock = mockVscode(directory);
    const subscriptions = registerSdkProviders(mock.vscode, directory);
    try {
        const text = 'local module = require("ws.module")\nmodule.sleep(5)\nmodule.';
        const doc = document(path.join(directory, 'main.ws'), text);
        const items = mock.providers.completion.provideCompletionItems(doc, doc.positionAt(text.length));
        assert.equal(items[0].label, 'sleep');
        const hover = mock.providers.hover.provideHover(doc, doc.positionAt(text.indexOf('sleep') + 2));
        assert.match(hover.contents.value, /milliseconds/);
        assert.equal(hover.contents.isTrusted, false);
        const definition = mock.providers.definition.provideDefinition(doc, doc.positionAt(text.indexOf('sleep') + 2));
        assert.equal(definition.uri.fsPath, path.join(directory, 'sdk/ws/module.wd'));
        assert.equal(definition.range.line, 1);
        const declarationAlias = document(path.join(directory, 'api.wd'), text);
        assert.equal(mock.providers.completion.provideCompletionItems(declarationAlias, declarationAlias.positionAt(text.length))[0].label, 'sleep');
        assert.equal(mock.providers.definition.provideDefinition(declarationAlias, declarationAlias.positionAt(text.indexOf('sleep') + 2)).uri.fsPath,
            path.join(directory, 'sdk/ws/module.wd'));
        const importDoc = document(path.join(directory, 'import.ws'), 'local module = require("ws.');
        const valueImports = mock.providers.completion.provideCompletionItems(importDoc, importDoc.positionAt(importDoc.getText().length));
        assert.deepEqual(valueImports.map(item => item.label), ['ws.module']);
        const declarationText = 'local type T = require("ws.';
        const declarationDoc = document(path.join(directory, 'interface.wd'), declarationText);
        assert(mock.providers.completion.provideCompletionItems(declarationDoc, declarationDoc.positionAt(declarationText.length)).some(item => item.label === 'ws.types'));
        const completeType = document(path.join(directory, 'complete.wd'), 'local type T = require("ws.types")');
        const typeDefinition = mock.providers.definition.provideDefinition(completeType, completeType.positionAt(completeType.getText().indexOf('ws.types') + 3));
        assert.equal(typeDefinition.uri.fsPath, path.join(directory, 'sdk/ws/types.wd'));
        assert.equal(aliasModule(text, 'module', text.length), 'ws.module');
        const shadow = 'local module = require("ws.module")\nlocal function f(module)\nmodule.';
        assert.equal(aliasModule(shadow, 'module', shadow.length), undefined);
        assert.deepEqual(imports('--[[\nlocal module = require("ws.module")'), []);
        assert.equal(maskLiterals('"中😀"\n--comment\ncode').length, '"中😀"\n--comment\ncode'.length);
    } finally { for (const item of subscriptions) item.dispose(); await fs.rm(directory, { recursive: true, force: true }); }
});

test('generated SDK top-level API index supports all framework modules and declaration targets', async () => {
    const sdkPath = path.join(__dirname, '../language/sdk/index.json');
    if (!existsSync(sdkPath)) return;
    const { normalizeIndex, moduleMembers } = require('../extensions/ws-language/sdk');
    const index = JSON.parse(await fs.readFile(sdkPath, 'utf8'));
    assert.equal(sdkDirectory(path.join(__dirname, '../extensions/ws-language')), path.dirname(sdkPath));
    const modules = normalizeIndex(index);
    assert.equal(modules.flatMap(value => value.apis).length, index.api_count);
    for (const module of modules) {
        assert(module.path.endsWith('.wd'));
        assert(existsSync(path.join(path.dirname(sdkPath), module.path)));
        if (module.scope !== 'declarations' && module.origin !== 'lualib') assert(module.apis.length > 0);
    }
    assert(!moduleMembers(modules.find(value => value.name === 'ws.conf')).some(api => api.name === 'ConfigFile:close'));
    assert(index.apis.every(api => api.path.endsWith('.wd')));
});

test('registered bare and nested library modules support aliases, member lookup and SDK diagnostics', async () => {
    const directory = await fs.realpath(await fs.mkdtemp(path.join(os.tmpdir(), 'ws-library-sdk-')));
    const sdk = path.join(directory, 'sdk');
    await fs.mkdir(path.join(sdk, 'codec'), { recursive: true });
    await fs.writeFile(path.join(sdk, 'cjson.wd'), 'local record Json\n   encode: function(value: string): string\n   version: string\nend\nreturn Json\n');
    await fs.writeFile(path.join(sdk, 'codec/json.wd'), 'local record Json\n   encode: function(value: string): string\nend\nreturn Json\n');
    const index = { modules: [
        { name: 'cjson', path: 'cjson.wd', origin: 'lualib', library_id: 'json', kind: 'c', profiles: ['server', 'test'] },
        { name: 'codec.json', path: 'codec/json.wd', origin: 'lualib', library_id: 'json', kind: 'lua', profiles: ['run', 'gen'] },
    ], apis: [
        { name: 'cjson.encode', module: 'cjson', path: 'cjson.wd', member: 'encode', kind: 'function', signature: 'cjson.encode: function(value: string): string', summary: 'Encode a string', line: 2 },
        { name: 'cjson.version', module: 'cjson', path: 'cjson.wd', member: 'version', kind: 'value', signature: 'cjson.version: string', line: 3 },
        { name: 'codec.json.encode', module: 'codec.json', path: 'codec/json.wd', member: 'encode', kind: 'function', signature: 'codec.json.encode: function(value: string): string', line: 2 },
    ] };
    await fs.writeFile(path.join(sdk, 'index.json'), JSON.stringify(index));
    const mock = mockVscode(directory);
    const subscriptions = registerSdkProviders(mock.vscode, directory);
    try {
        for (const [prefix, expected] of [['cj', ['cjson']], ['codec.', ['codec.json']], ['', ['cjson', 'codec.json']]]) {
            const text = `local json = require("${prefix}`;
            const doc = document(path.join(directory, 'main.ws'), text);
            assert.deepEqual(mock.providers.completion.provideCompletionItems(doc, doc.positionAt(text.length)).map(item => item.label), expected);
        }
        for (const [name, target] of [['cjson', 'cjson.wd'], ['codec.json', 'codec/json.wd']]) {
            const text = `local json = require "${name}"\njson.encode("data")\njson.`;
            const doc = document(path.join(directory, 'main.ws'), text);
            const items = mock.providers.completion.provideCompletionItems(doc, doc.positionAt(text.length));
            assert(items.some(item => item.label === 'encode'));
            if (name === 'cjson') assert.equal(items.find(item => item.label === 'version').kind, mock.vscode.CompletionItemKind.Value);
            const position = doc.positionAt(text.indexOf('encode') + 2);
            const hover = mock.providers.hover.provideHover(doc, position);
            assert.match(hover.contents.value, /function\(value: string\)/);
            const definition = mock.providers.definition.provideDefinition(doc, position);
            assert.equal(definition.uri.fsPath, path.join(sdk, target));
            assert.equal(definition.range.line, 1);
            const imported = mock.providers.definition.provideDefinition(doc, doc.positionAt(text.indexOf(name) + 1));
            assert.equal(imported.uri.fsPath, path.join(sdk, target));
            const result = parseResult(JSON.stringify(response(false, [{ file: '@sdk/' + target, line: 2, column: 1, severity: 'error', message: 'library mismatch' }])), 1, directory, sdk);
            assert.equal(result.diagnostics[0].file, path.join(sdk, target));
        }
        await fs.writeFile(path.join(sdk, 'unregistered.wd'), 'return {}\n');
        const diagnostics = file => JSON.stringify(response(false, [{ file, line: 1, column: 1, severity: 'error', message: 'bad' }]));
        assert.throws(() => parseResult(diagnostics('@sdk/unregistered.wd'), 1, directory, sdk), /unavailable/);
        const outside = await fs.realpath(await fs.mkdtemp(path.join(os.tmpdir(), 'ws-unregistered-sdk-')));
        try {
            const file = path.join(outside, 'external.wd');
            await fs.writeFile(file, 'return {}\n');
            assert.throws(() => parseResult(diagnostics(file), 1, directory, sdk), /out-of-project/);
        } finally { await fs.rm(outside, { recursive: true, force: true }); }
        assert.equal(aliasModule('local json = require("codec.json")\njson.', 'json', 48), 'codec.json');
        assert.deepEqual(imports('-- local json = require("cjson")\nlocal s = [[require("codec.json")]]'), []);
    } finally { for (const item of subscriptions) item.dispose(); await fs.rm(directory, { recursive: true, force: true }); }
});

test('SDK catalogs reject conflicting names, paths, duplicate members and unregistered targets', () => {
    const module = { name: 'codec.json', path: 'codec/json.wd', apis: [] };
    for (const conflicting of [
        { ...module }, { name: 'Codec.JSON', path: 'other.wd' }, { name: 'other', path: 'Codec/json.wd' },
        { name: '../outside', path: 'outside.wd' }, { name: 'other', path: '../outside.wd' },
    ]) assert.throws(() => normalizeIndex({ modules: [module, conflicting] }), /SDK/);
    const api = { name: 'codec.json.encode', member: 'encode', path: 'codec/json.wd', line: 2 };
    assert.throws(() => normalizeIndex({ modules: [{ ...module, apis: [api, api] }] }), /duplicate/);
    assert.throws(() => normalizeIndex({ modules: [{ ...module, apis: [{ ...api, path: 'unregistered.wd' }] }] }), /unregistered/);
    assert.throws(() => normalizeIndex({ modules: [{ ...module, apis: [{ ...api, member: '../encode' }] }] }), /duplicate|unregistered/);
});

test('single WS extension contributes the WS debugger with explicit launch contracts', async () => {
    const manifest = JSON.parse(await fs.readFile(path.join(__dirname, '../extensions/ws-language/package.json'), 'utf8'));
    const debug = manifest.contributes.debuggers.find(value => value.type === 'ws');
    assert.deepEqual(debug.languages, ['ws']);
    assert.deepEqual(debug.configurationAttributes.launch.required, ['wsProgram']);
    assert(manifest.contributes.commands.some(command => command.command === 'wsLanguage.startDebugListener'));
    const root = path.resolve('/tmp/ws-project');
    const mock = mockVscode(root, { compilerPath: './bin/ws', projectRoot: 'modules' });
    const folder = mock.vscode.workspace.workspaceFolders[0];
    const result = launchSettings(mock.vscode, folder, { wsProgram: 'runtime.ws', project: 'modules', buildOutput: '../out' });
    assert.equal(result.wsProgram, path.join(root, 'runtime.ws'));
    assert.equal(result.executable, path.join(root, 'modules/bin/ws'));
    assert.equal(result.buildBeforeLaunch, true);
    assert.equal(launchSettings(mock.vscode, folder, { wsProgram: 'runtime.ws' }).buildBeforeLaunch, false);
    assert.throws(() => launchSettings(mock.vscode, folder, { wsProgram: 'runtime.wd' }), /runtime configuration/);
    mock.vscode.workspace.isTrusted = false;
    assert.throws(() => launchSettings(mock.vscode, folder, { wsProgram: 'runtime.ws' }), /Trust/);
});

test('WS launch prebuilds before spawning, owns one session and stops only its own process', async () => {
    const directory = path.resolve('/tmp/ws-debug-project');
    const mock = mockVscode(directory, { compilerPath: '/tmp/ws executable' });
    let provider;
    let factory;
    let owner;
    let stopped = 0;
    const connections = new Map();
    const calls = [];
    const sessions = [];
    const child = fakeChild();
    child.pid = 12345; child.exitCode = null;
    child.kill = signal => { child.signals.push(signal); setImmediate(() => { child.exitCode = 0; child.emit('exit', 0, signal); }); return true; };
    mock.vscode.DebugAdapterInlineImplementation = class { constructor(implementation) { this.implementation = implementation; } };
    mock.vscode.debug = {
        registerDebugConfigurationProvider: (_type, value) => { provider = value; return { dispose() {} }; },
        registerDebugAdapterDescriptorFactory: (_type, value) => { factory = value; return { dispose() {} }; },
        startDebugging: async (_folder, config) => { sessions.push(config); return true; },
    };
    const makeConnection = pid => {
        const connection = { token: `connection-${pid}`, identity: { pid, configuration: path.join(directory, 'runtime.ws') },
            onDidSendMessage() {}, messages: [], handleMessage(message) { this.messages.push(message); }, dispose() { this.disposed = true; } };
        connections.set(connection.token, connection); return connection;
    };
    const controller = createWsDebugger(mock.vscode, {
        hubFactory: value => { owner = value; return { start: async () => '/tmp/ws-debug-test.sock', claim: token => connections.get(token), stop: async () => { stopped++; }, dispose: async () => {} }; },
        compiler: settings => { calls.push({ build: settings }); return { cancel() {}, promise: Promise.resolve({ result: { ...response(), output_directory: '/tmp/out/current' }, stderr: '' }) }; },
        spawnProcess: (executable, args, options) => {
            calls.push({ executable, args, options });
            setImmediate(() => { child.emit('spawn'); owner.onConnection(makeConnection(child.pid)); });
            return child;
        },
    });
    try {
        const config = await provider.resolveDebugConfigurationWithSubstitutedVariables(mock.vscode.workspace.workspaceFolders[0], {
            type: 'ws', request: 'launch', wsProgram: 'runtime.ws', project: 'modules', buildOutput: '../out',
        });
        assert.equal(calls[0].build.command, 'build');
        assert.equal(calls[0].build.project, path.join(directory, 'modules'));
        assert.equal(calls[1].options.shell, false);
        assert.deepEqual(calls[1].args, ['--debug-connect', '/tmp/ws-debug-test.sock', '--debug-wait', path.join(directory, 'runtime.ws')]);
        assert.equal(sessions.length, 0, 'launch must not create a second attach session');
        const adapter = (await factory.createDebugAdapterDescriptor({ configuration: config })).implementation;
        adapter.handleMessage({ type: 'request', seq: 1, command: 'launch', arguments: {} });
        assert.equal(connections.get('connection-12345').messages[0].command, 'launch');
        const independent = makeConnection(54321);
        assert.equal(await owner.onConnection(independent), true);
        assert.equal(sessions[0].type, 'ws');
        const externalAdapter = (await factory.createDebugAdapterDescriptor({ configuration: sessions[0] })).implementation;
        externalAdapter.dispose();
        assert.equal(child.signals.length, 0, 'detaching an independent process must not stop the launched process');
        adapter.handleMessage({ type: 'request', seq: 2, command: 'disconnect', arguments: {} });
        await new Promise(resolve => setImmediate(resolve));
        assert.deepEqual(child.signals, ['SIGTERM']);
        assert.equal(independent.disposed, true);
    } finally { await controller.dispose(); }
    assert.equal(stopped, 0, 'releasing this owner must not stop another extension owner');
});

test('WS failed prebuild and untrusted launch never spawn a business process', async () => {
    const mock = mockVscode(path.resolve('/tmp/ws-debug-project'));
    let provider;
    let spawned = 0;
    mock.vscode.debug = {
        registerDebugConfigurationProvider: (_type, value) => { provider = value; return { dispose() {} }; },
        registerDebugAdapterDescriptorFactory: () => ({ dispose() {} }),
    };
    const controller = createWsDebugger(mock.vscode, {
        hubFactory: () => ({ start: async () => '', dispose: async () => {}, stop: async () => {} }),
        compiler: () => ({ cancel() {}, promise: Promise.resolve({ result: response(false, []), stderr: '' }) }),
        spawnProcess: () => { spawned++; throw new Error('must not spawn'); },
    });
    try {
        const config = { type: 'ws', request: 'launch', wsProgram: 'runtime.ws', project: 'modules' };
        assert.equal(await provider.resolveDebugConfigurationWithSubstitutedVariables(mock.vscode.workspace.workspaceFolders[0], config), undefined);
        assert(mock.errors.at(-1).includes('pre-launch build failed'));
        mock.vscode.workspace.isTrusted = false;
        assert.equal(await provider.resolveDebugConfigurationWithSubstitutedVariables(mock.vscode.workspace.workspaceFolders[0], config), undefined);
        assert(mock.errors.at(-1).includes('Trust this workspace'));
        assert.equal(spawned, 0);
    } finally { await controller.dispose(); }
});

const binary = path.resolve(process.env.WS_BINARY || defaultWorkspaceBinary(path.resolve(__dirname, '..')));
test('real ws compiler JSON is consumed by the same extension runner', { skip: !existsSync(binary) || !process.env.WS_LANGUAGE_INTEGRATION }, async () => {
    const directory = await fs.realpath(await fs.mkdtemp(path.join(os.tmpdir(), 'ws-language-real-')));
    const file = path.join(directory, 'main.ws');
    try {
        await fs.writeFile(path.join(directory, 'package.wd'), 'return {module="app"}\n');
        await fs.writeFile(file, 'local answer: integer = 42\nreturn answer\n');
        const result = await runCompiler({ command: 'check', executable: binary, project: directory, file }).promise;
        assert.equal(result.result.success, true);
        assert.equal(result.result.compiler_core, 'ws');
        assert.match(result.result.core_version, /^\d+\.\d+\.\d+/);
        assert.match(result.result.core_origin.commit, /^[a-f0-9]{40}$/);
        assert.notEqual(result.result.core_version, result.result.core_origin.version);
        const libraryFile = path.join(directory, 'libraries.ws');
        await fs.writeFile(libraryFile, 'local native = require("example.native")\nlocal text = require("example.text")\nlocal compat = require("example.compat")\nlocal answer: integer = native.add(2, 3)\nlocal greeting: string = compat.label(text.greet("WS"))\nreturn answer, greeting\n');
        const libraries = await runCompiler({ command: 'check', executable: binary, project: directory, file: libraryFile }).promise;
        assert.equal(libraries.result.success, true);
        await fs.writeFile(libraryFile, 'local native = require("example.native")\nreturn native.add("wrong", 3)\n');
        const invalidLibraryCall = await runCompiler({ command: 'check', executable: binary, project: directory, file: libraryFile }).promise;
        assert.equal(invalidLibraryCall.result.success, false);
        assert(invalidLibraryCall.result.diagnostics.length > 0);
        await fs.unlink(libraryFile);
        const declarationFile = path.join(directory, 'shape.wd');
        await fs.writeFile(declarationFile, 'local record Shape\n    value: integer\nend\nreturn Shape\n');
        const declaration = await runCompiler({ command: 'check', executable: binary, project: directory, file: declarationFile }).promise;
        assert.equal(declaration.result.success, true);
        assert(!declaration.result.files.some(item => item.path === 'shape.lua'));
        const built = await runCompiler({ command: 'build', executable: binary, project: directory }).promise;
        assert.equal(built.result.success, true);
        assert.equal(built.result.output_directory, path.join(directory, '.ws-build/current'));
        const manifest = JSON.parse(await fs.readFile(path.join(built.result.output_directory, '.ws-build.json'), 'utf8'));
        assert.equal(manifest.compiler_core, 'ws');
        assert.equal(manifest.core_version, result.result.core_version);
        assert.deepEqual(manifest.core_origin, result.result.core_origin);
        assert.match(await fs.readFile(path.join(built.result.output_directory, 'main.lua'), 'utf8'), /answer/);
        await fs.writeFile(file, 'local answer: string = 42\nreturn answer\n');
        const failed = await runCompiler({ command: 'check', executable: binary, project: directory, file }).promise;
        assert.equal(failed.result.success, false);
        assert(failed.result.diagnostics.length > 0);
        await fs.writeFile(file, 'local answer: integer = 42\nreturn answer\n');
        const testFile = path.join(directory, 'sample.test.ws');
        await fs.writeFile(testFile, 'local test = require("ws.test")\nreturn test\n');
        const blockedTest = await runCompiler({ command: 'check', executable: binary, project: directory, file: testFile }).promise;
        assert.equal(blockedTest.result.success, false);
        const allowedTest = await runCompiler({ command: 'check', executable: binary, project: directory, file: testFile, profile: 'test' }).promise;
        assert.equal(allowedTest.result.success, true);
    } finally { await fs.rm(directory, { recursive: true, force: true }); }
});

test('production compiler uses its embedded WS core despite invalid external compiler search roots', { skip: !existsSync(binary) || !process.env.WS_LANGUAGE_INTEGRATION }, async () => {
    const directory = await fs.realpath(await fs.mkdtemp(path.join(os.tmpdir(), 'ws-core-embedded-')));
    const file = path.join(directory, 'main.ws');
    await fs.writeFile(path.join(directory, 'package.wd'), 'return {module="app"}\n');
    await fs.writeFile(file, 'local answer: integer = 42\nreturn answer\n');
    try {
        const unavailable = path.join(directory, 'missing-compiler-root');
        const request = runCompiler({ command: 'check', executable: binary, project: directory, file }, (program, args, options) => spawn(program, args, {
            ...options, env: { ...process.env, WS_COMPILER_CORE_ROOT: unavailable, LUA_PATH: path.join(unavailable, '?.lua'), LUA_CPATH: path.join(unavailable, '?.so') },
        }));
        const { result } = await request.promise;
        assert.equal(result.success, true);
        assert.equal(result.compiler_core, 'ws');
    } finally { await fs.rm(directory, { recursive: true, force: true }); }
});

test('real generator editor checks are read-only and execution writes only after the explicit command', { skip: !existsSync(binary) || !process.env.WS_LANGUAGE_INTEGRATION }, async () => {
    const directory = await fs.realpath(await fs.mkdtemp(path.join(os.tmpdir(), 'ws-gen-editor-real-')));
    const file = path.join(directory, 'schema.gen.ws');
    await fs.writeFile(path.join(directory, 'package.wd'), 'return {module="app"}\n');
    await fs.writeFile(file, 'local f=assert(io.open("generated.ws","w"))\nf:write("return {answer=42}\\n")\nf:close()\n');
    const mock = mockVscode(directory, { compilerPath: binary });
    mock.vscode.window.activeTextEditor = { document: document(file, await fs.readFile(file, 'utf8')) };
    const controller = createController(mock.vscode);
    try {
        assert.equal((await controller.check()).success, true);
        assert.equal(existsSync(path.join(directory, 'generated.ws')), false);
        assert.equal((await mock.commands.get('wsLanguage.runCurrentGenerator')()).success, true);
        assert.equal(await fs.readFile(path.join(directory, 'generated.ws'), 'utf8'), 'return {answer=42}\n');
        const built = await controller.build();
        assert.equal(built.success, true);
        assert(!built.files.some(entry => entry.path.endsWith('.gen.lua')));
        assert.equal(mock.errors.length, 0);
    } finally { controller.dispose(); await fs.rm(directory, { recursive: true, force: true }); }
});

test('real ordinary WS directive executes through the editor without metadata and script profile remains explicit', { skip: !existsSync(binary) || !process.env.WS_LANGUAGE_INTEGRATION }, async () => {
    const directory = await fs.realpath(await fs.mkdtemp(path.join(os.tmpdir(), 'ws-directive-editor-')));
    const source = path.join(directory, 'main.ws');
    const tool = path.join(directory, 'tool.ws');
    await fs.writeFile(source, '--ws:gen ws run tool.ws\nreturn {}\n');
    await fs.writeFile(tool, 'local f=assert(io.open("produced.txt","w"))\nf:write("OK")\nf:close()\n');
    const settings = { compilerPath: binary, profile: 'server' };
    const mock = mockVscode(directory, settings);
    mock.vscode.window.activeTextEditor = { document: document(source, await fs.readFile(source, 'utf8')) };
    const controller = createController(mock.vscode);
    try {
        const generated = await mock.commands.get('wsLanguage.runCurrentGenerator')();
        assert.equal(generated.success, true);
        assert.equal(generated.entries[0].kind, 'directive');
        assert.equal(await fs.readFile(path.join(directory, 'produced.txt'), 'utf8'), 'OK');
        mock.vscode.window.activeTextEditor = { document: document(tool, await fs.readFile(tool, 'utf8')) };
        assert.equal((await controller.check()).success, false);
        settings.profile = 'script';
        assert.equal((await controller.check()).success, true);
        assert.equal(mock.errors.length, 0);
    } finally { controller.dispose(); await fs.rm(directory, { recursive: true, force: true }); }
});

'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs/promises');
const net = require('node:net');
const os = require('node:os');
const path = require('node:path');
const Module = require('node:module');
const { spawn } = require('node:child_process');
const { existsSync } = require('node:fs');
const { DapParser, DebugListener, frame, MAX_BODY, MAX_HEADER } = require('../extensions/ws-lua-debug/listener');
const { acquireDebugHub } = require('../extensions/ws-lua-debug/hub');
const { createWsDebugger } = require('../extensions/ws-language/debugger');
const { defaultWorkspaceBinary } = require('../extensions/ws-language/compiler');

function eventually(predicate, message = 'condition timed out', timeout = 3000) {
    const deadline = Date.now() + timeout;
    return new Promise((resolve, reject) => {
        const poll = () => {
            if (predicate()) resolve();
            else if (Date.now() > deadline) reject(new Error(message));
            else setTimeout(poll, 5);
        };
        poll();
    });
}

async function peer(socketPath) {
    const socket = net.createConnection(socketPath);
    const messages = [];
    const parser = new DapParser(message => messages.push(message));
    socket.on('data', data => parser.push(data));
    socket.on('error', () => {});
    await new Promise((resolve, reject) => { socket.once('connect', resolve); socket.once('error', reject); });
    return { socket, messages };
}

test('DAP framing preserves UTF-8, partial headers/bodies and consecutive frames', () => {
    const received = [];
    const parser = new DapParser(message => received.push(message));
    const values = [
        { seq: 1, type: 'event', event: 'output', body: { output: '配置 / 😀' } },
        { seq: 2, type: 'response', command: 'threads', request_seq: 4, success: true },
    ];
    const bytes = Buffer.concat(values.map(frame));
    for (let i = 0; i < bytes.length; i += 3) parser.push(bytes.subarray(i, i + 3));
    assert.deepEqual(received, values);
});

test('DAP framing rejects oversized, ambiguous and invalid UTF-8 input', () => {
    const reject = input => assert.throws(() => new DapParser(() => {}).push(input));
    reject(Buffer.from('x'.repeat(MAX_HEADER + 1)));
    reject(Buffer.from(`Content-Length: ${MAX_BODY + 1}\r\n\r\n`));
    reject(Buffer.from('Content-Length: 2\r\nContent-Length: 2\r\n\r\n{}'));
    reject(Buffer.from('Content-Length: 2\r\n\r\n{}'));
    reject(Buffer.concat([Buffer.from('Content-Length: 2\r\n\r\n'), Buffer.from([0xc3, 0x28])]));
});

test('listener refuses an existing ordinary file without replacing it', async () => {
    const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'ws-ide-'));
    const socketPath = path.join(directory, 'debug.sock');
    try {
        await fs.writeFile(socketPath, 'keep this file');
        const listener = new DebugListener({ onConnection: () => false });
        await assert.rejects(listener.start(socketPath), /Refusing to replace/);
        assert.equal(await fs.readFile(socketPath, 'utf8'), 'keep this file');
    } finally {
        await fs.rm(directory, { recursive: true, force: true });
    }
});

test('combined WS and Lua compatibility extensions share one listener without competing binds', async () => {
    const directory = await fs.realpath(await fs.mkdtemp(path.join(os.tmpdir(), 'ws-hub-')));
    const socketPath = path.join(directory, 'debug.sock');
    const accepted = [];
    const legacy = acquireDebugHub({ id: 'test-legacy', priority: 0, onConnection: () => { throw new Error('WS owner should receive new connections'); } });
    const combined = acquireDebugHub({ id: 'test-ws', priority: 10, onConnection: connection => { accepted.push(connection); return true; } });
    let first;
    let second;
    try {
        assert.equal(legacy.listener, combined.listener);
        assert.equal(await legacy.start(socketPath), socketPath);
        assert.equal(await combined.start(socketPath), socketPath);
        await assert.rejects(combined.start(path.join(directory, 'different.sock')), /already using/);
        first = await peer(socketPath);
        first.socket.write(`WSDBG1 ${JSON.stringify({ pid: 101, configuration: '/project/runtime.ws', protocol: 1 })}\n`);
        await eventually(() => accepted.length === 1);
        combined.claim(accepted[0].token);
        await legacy.dispose();
        assert.equal((await fs.stat(socketPath)).isSocket(), true);
        second = await peer(socketPath);
        second.socket.write(`WSDBG1 ${JSON.stringify({ pid: 202, configuration: '/project/runtime.ws', protocol: 1 })}\n`);
        await eventually(() => accepted.length === 2);
        combined.claim(accepted[1].token);
        accepted[0].dispose();
        assert.equal(accepted[1].ended, false);
    } finally {
        first?.socket.destroy(); second?.socket.destroy();
        await legacy.dispose(); await combined.dispose();
        await fs.rm(directory, { recursive: true, force: true });
    }
});

test('VS Code bridge creates independent sessions for two ws processes', async () => {
    const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'ws-ide-'));
    const socketPath = path.join(directory, 'debug.sock');
    const commands = new Map();
    const sessions = [];
    const output = [];
    let factory;
    let extension;
    let first;
    let second;
    const fakeVscode = {
        workspace: {
            isTrusted: true,
            workspaceFolders: [{ uri: { fsPath: directory }, name: 'sample' }],
            getConfiguration: () => ({ get: () => socketPath }),
        },
        window: {
            createOutputChannel: () => ({ appendLine: line => output.push(line), show() {}, dispose() {} }),
            showErrorMessage: async message => { throw new Error(message); },
        },
        commands: { registerCommand: (name, callback) => { commands.set(name, callback); return { dispose() {} }; } },
        DebugAdapterInlineImplementation: class { constructor(implementation) { this.implementation = implementation; } },
        debug: {
            registerDebugConfigurationProvider: () => ({ dispose() {} }),
            registerDebugAdapterDescriptorFactory: (_type, value) => { factory = value; return { dispose() {} }; },
            startDebugging: async (folder, configuration) => {
                const adapter = factory.createDebugAdapterDescriptor({ configuration }).implementation;
                const messages = [];
                adapter.onDidSendMessage(message => messages.push(message));
                sessions.push({ folder, configuration, adapter, messages });
                return true;
            },
        },
    };
    const originalLoad = Module._load;
    try {
        Module._load = function (request, ...rest) {
            return request === 'vscode' ? fakeVscode : originalLoad.call(this, request, ...rest);
        };
        extension = require('../extensions/ws-lua-debug/extension');
    } finally { Module._load = originalLoad; }
    const context = { subscriptions: [] };
    try {
        extension.activate(context);
        assert.equal(await commands.get('wsLuaDebug.startListener')(), socketPath);
        assert.equal((await fs.stat(socketPath)).mode & 0o777, 0o600);
        first = await peer(socketPath);
        second = await peer(socketPath);
        const handshake = pid => Buffer.from(`WSDBG1 ${JSON.stringify({ pid, configuration: path.join(directory, `runtime-${pid}.lua`), protocol: 1 })}\n`);
        const early = { seq: 1, type: 'event', event: 'initialized' };
        const hello = handshake(111);
        first.socket.write(hello.subarray(0, 4));
        first.socket.write(Buffer.concat([hello.subarray(4), frame(early)]));
        second.socket.write(handshake(222));
        await eventually(() => sessions.length === 2);
        const a = sessions.find(session => session.configuration.name.includes('111'));
        const b = sessions.find(session => session.configuration.name.includes('222'));
        assert.notEqual(a.configuration.__wsConnection, b.configuration.__wsConnection);
        assert.equal(a.folder.name, 'sample');
        assert.match(a.configuration.name, /runtime-111.lua/);
        await eventually(() => a.messages.length === 1);
        assert.deepEqual(a.messages[0], early);
        assert.equal(b.messages.length, 0);
        a.adapter.handleMessage({ seq: 1, type: 'request', command: 'pause' });
        await eventually(() => first.messages.length === 1);
        assert.equal(first.messages[0].command, 'pause');
        assert.equal(second.messages.length, 0);
        first.socket.write(frame({ seq: 2, type: 'event', event: 'stopped', body: { reason: 'pause' } }));
        await eventually(() => a.messages.length === 2);
        assert.equal(b.messages.length, 0);
        a.adapter.dispose();
        await eventually(() => first.socket.destroyed);
        assert.equal(second.socket.destroyed, false);
        b.adapter.handleMessage({ seq: 3, type: 'request', command: 'threads' });
        await eventually(() => second.messages.length === 1);
        assert.equal(second.messages[0].command, 'threads');
        await commands.get('wsLuaDebug.stopListener')();
        await eventually(() => second.socket.destroyed);
        await assert.rejects(fs.stat(socketPath), { code: 'ENOENT' });
        assert(output.some(line => line.includes('--debug-connect')));
    } finally {
        if (first) first.socket.destroy();
        if (second) second.socket.destroy();
        await extension.deactivate();
        for (const disposable of context.subscriptions) disposable.dispose();
        await fs.rm(directory, { recursive: true, force: true });
    }
});

const binary = path.resolve(process.env.WS_BINARY || defaultWorkspaceBinary(path.resolve(__dirname, '..')));
test('real ws connects through the VS Code listener and inline adapter', { skip: !existsSync(binary) }, async () => {
    const directory = await fs.realpath(await fs.mkdtemp(path.join(os.tmpdir(), 'ws-ide-')));
    const socketPath = path.join(directory, 'debug.sock');
    const source = path.join(directory, 'modules/demo/main.lua');
    const configuration = path.join(directory, 'runtime.lua');
    await fs.mkdir(path.dirname(source), { recursive: true });
    await fs.writeFile(path.join(path.dirname(source), 'package.wd'), 'return {module="demo"}\n');
    await fs.writeFile(source, 'local module = require "ws.module"\nlocal function increment(x)\n    local result = x + 1\n    return result\nend\nreturn {init=function()\n    local answer = increment(7)\n    print("INLINE_DONE", answer)\n    module.sleep(1)\nend}\n');
    await fs.writeFile(configuration, 'return {source_root="modules",modules={demo={entry_script="demo/main.lua"}},start={{name="demo"}}}\n');
    let factory;
    let session;
    let processHandle;
    const messages = [];
    const commands = new Map();
    const errors = [];
    const fakeVscode = {
        workspace: { isTrusted: true, workspaceFolders: [{ uri: { fsPath: directory } }],
            getConfiguration: () => ({ get: () => socketPath }) },
        window: {
            createOutputChannel: () => ({ appendLine() {}, show() {}, dispose() {} }),
            showErrorMessage: async value => { errors.push(value); },
        },
        commands: { registerCommand: (name, callback) => { commands.set(name, callback); return { dispose() {} }; } },
        DebugAdapterInlineImplementation: class { constructor(implementation) { this.implementation = implementation; } },
        debug: {
            registerDebugConfigurationProvider: () => ({ dispose() {} }),
            registerDebugAdapterDescriptorFactory: (_type, value) => { factory = value; return { dispose() {} }; },
            startDebugging: async (_folder, config) => {
                const adapter = factory.createDebugAdapterDescriptor({ configuration: config }).implementation;
                adapter.onDidSendMessage(message => messages.push(message));
                session = { adapter, config };
                return true;
            },
        },
    };
    const originalLoad = Module._load;
    let extension;
    try {
        Module._load = function (request, ...rest) { return request === 'vscode' ? fakeVscode : originalLoad.call(this, request, ...rest); };
        delete require.cache[require.resolve('../extensions/ws-lua-debug/extension')];
        extension = require('../extensions/ws-lua-debug/extension');
    } finally { Module._load = originalLoad; }
    const context = { subscriptions: [] };
    let sequence = 0;
    const request = async (command, args = {}) => {
        const seq = ++sequence;
        session.adapter.handleMessage({ seq, type: 'request', command, arguments: args });
        await eventually(() => messages.some(message => message.type === 'response' && message.request_seq === seq), `no ${command} response`);
        const response = messages.find(message => message.type === 'response' && message.request_seq === seq);
        assert.equal(response.success, true, JSON.stringify(response));
        return response.body;
    };
    try {
        extension.activate(context);
        assert.equal(await commands.get('wsLuaDebug.startListener')(), socketPath, errors.join('\n'));
        processHandle = spawn(binary, ['--debug-connect', socketPath, '--debug-wait', configuration], { cwd: directory });
        let stdout = '';
        let stderr = '';
        processHandle.stdout.on('data', bytes => { stdout += bytes; });
        processHandle.stderr.on('data', bytes => { stderr += bytes; });
        await eventually(() => session || processHandle.exitCode !== null, 'ws did not connect');
        assert(session, stderr);
        assert(session.config.name.includes(String(processHandle.pid)));
        await request('initialize', { adapterID: 'ws-lua', linesStartAt1: true, columnsStartAt1: true, pathFormat: 'path' });
        await request('attach');
        const breakpoints = await request('setBreakpoints', { source: { path: source }, breakpoints: [{ line: 3 }] });
        assert.equal(breakpoints.breakpoints.length, 1);
        await request('configurationDone');
        await eventually(() => messages.some(message => message.event === 'stopped'), 'real breakpoint did not stop');
        const stopped = messages.find(message => message.event === 'stopped');
        const stack = await request('stackTrace', { threadId: stopped.body.threadId });
        assert(stack.stackFrames.some(item => item.source.path === source && item.line === 3));
        await request('continue', { threadId: stopped.body.threadId });
        await eventually(() => processHandle.exitCode !== null, 'ws did not finish after continue');
        assert.equal(processHandle.exitCode, 0, stderr);
        assert.match(stdout, /INLINE_DONE\s+8/);
        assert(messages.some(message => message.event === 'exited'));
        assert.equal(errors.length, 0, errors.join('\n'));
    } finally {
        if (processHandle && processHandle.exitCode === null) {
            processHandle.kill('SIGTERM');
            await new Promise(resolve => processHandle.once('exit', resolve));
        }
        await extension.deactivate();
        for (const disposable of context.subscriptions) disposable.dispose();
        await fs.rm(directory, { recursive: true, force: true });
    }
});

test('real WS launch and independent process debug original WS breakpoints, stepping, variables and captured source',
    { skip: !existsSync(binary) || !process.env.WS_DEBUG_WS_INTEGRATION }, async () => {
    const directory = await fs.realpath(await fs.mkdtemp(path.join(os.tmpdir(), 'ws-source-debug-')));
    const project = path.join(directory, 'modules');
    const source = path.join(project, 'app/main.ws');
    const configuration = path.join(directory, 'runtime.ws');
    const artifacts = path.join(directory, 'artifacts');
    const socketPath = path.join(directory, 'debug.sock');
    const sourceText = 'local module = require("ws.module")\nlocal function increment(value: integer): integer\n    local result: integer = value + 1\n    return result\nend\nreturn {init=function()\n    local answer: integer = increment(7)\n    print("WS_DEBUG_SOURCE_OK", answer)\n    module.sleep(1)\nend}\n';
    await fs.mkdir(path.dirname(source), { recursive: true });
    await fs.writeFile(path.join(path.dirname(source), 'package.wd'), 'return {module="app"}\n');
    await fs.writeFile(source, sourceText);
    await fs.writeFile(configuration, `local root: string = ${JSON.stringify(path.join(artifacts, 'current'))}\nreturn {source_root=root,modules={app={entry_script="app/main.ws"}},start={{name="app"}}}\n`);
    let factory;
    let provider;
    let launchChild;
    let externalChild;
    let externalOutput = '';
    let externalError = '';
    const sessions = [];
    const errors = [];
    const commands = new Map();
    const folder = { uri: { fsPath: directory, scheme: 'file' }, name: 'ws-source-debug' };
    const vscode = {
        workspace: { isTrusted: true, workspaceFolders: [folder], saveAll: async () => true,
            getConfiguration: () => ({ get: (key, fallback) => key === 'debugSocketPath' ? socketPath : fallback }) },
        window: { createOutputChannel: () => ({ appendLine() {}, append() {}, show() {}, dispose() {} }), showErrorMessage: async value => { errors.push(value); } },
        commands: { registerCommand: (name, callback) => { commands.set(name, callback); return { dispose() {} }; } },
        DebugAdapterInlineImplementation: class { constructor(implementation) { this.implementation = implementation; } },
        debug: {
            registerDebugConfigurationProvider: (_type, value) => { provider = value; return { dispose() {} }; },
            registerDebugAdapterDescriptorFactory: (_type, value) => { factory = value; return { dispose() {} }; },
            startDebugging: async (_folder, config) => {
                const adapter = (await factory.createDebugAdapterDescriptor({ configuration: config })).implementation;
                const session = { adapter, config, messages: [] };
                adapter.onDidSendMessage(message => session.messages.push(message));
                sessions.push(session); return true;
            },
        },
    };
    const controller = createWsDebugger(vscode, { spawnProcess: (...args) => { launchChild = spawn(...args); return launchChild; } });
    let sequence = 0;
    const request = async (session, command, args = {}) => {
        const seq = ++sequence;
        session.adapter.handleMessage({ seq, type: 'request', command, arguments: args });
        await eventually(() => session.messages.some(message => message.type === 'response' && message.request_seq === seq), `no WS ${command} response`, 10000);
        const result = session.messages.find(message => message.type === 'response' && message.request_seq === seq);
        assert.equal(result.success, true, JSON.stringify(result)); return result.body;
    };
    const stopped = session => session.messages.filter(message => message.event === 'stopped');
    const topFrame = async session => {
        const threadId = stopped(session).at(-1).body.threadId;
        const stack = await request(session, 'stackTrace', { threadId });
        const frame = stack.stackFrames.find(value => value.source?.path === source);
        assert(frame, JSON.stringify(stack)); return { frame, threadId };
    };
    const locals = async (session, frameId) => {
        const scopes = await request(session, 'scopes', { frameId });
        const scope = scopes.scopes.find(value => value.name === 'Locals');
        return (await request(session, 'variables', { variablesReference: scope.variablesReference })).variables;
    };
    const configure = async (session, command) => {
        await request(session, 'initialize', { adapterID: 'ws', linesStartAt1: true, columnsStartAt1: true, pathFormat: 'path' });
        await request(session, command);
        const result = await request(session, 'setBreakpoints', { source: { path: source }, breakpoints: [{ line: 3 }] });
        assert.equal(result.breakpoints[0].verified, true, JSON.stringify(result));
        await request(session, 'configurationDone');
        await eventually(() => stopped(session).length > 0, 'original WS breakpoint did not stop', 10000);
    };
    try {
        const config = await provider.resolveDebugConfigurationWithSubstitutedVariables(folder, {
            type: 'ws', request: 'launch', name: 'WS source launch', wsExecutable: binary,
            wsProgram: configuration, project, buildOutput: artifacts,
        });
        assert(config, errors.join('\n'));
        const launched = { config, messages: [] };
        launched.adapter = (await factory.createDebugAdapterDescriptor({ configuration: config })).implementation;
        launched.adapter.onDidSendMessage(message => launched.messages.push(message));
        await configure(launched, 'launch');
        const initial = await topFrame(launched);
        assert.equal(initial.frame.line, 3);
        assert(initial.frame.source.sourceReference > 0);
        const original = await request(launched, 'source', { sourceReference: initial.frame.source.sourceReference });
        assert.equal(original.content, sourceText);
        assert.equal((await locals(launched, initial.frame.id)).find(value => value.name === 'value').value, '7');
        const before = stopped(launched).length;
        await request(launched, 'next', { threadId: initial.threadId });
        await eventually(() => stopped(launched).length > before, 'WS step did not stop', 10000);
        const stepped = await topFrame(launched);
        assert.equal(stepped.frame.line, 4);
        assert.equal((await locals(launched, stepped.frame.id)).find(value => value.name === 'result').value, '8');

        externalChild = spawn(binary, ['--debug-connect', socketPath, '--debug-wait', configuration], { cwd: directory });
        externalChild.stdout.on('data', bytes => { externalOutput += bytes; });
        externalChild.stderr.on('data', bytes => { externalError += bytes; });
        await eventually(() => sessions.length === 1 || externalChild.exitCode !== null, 'independent WS did not attach', 10000);
        assert.equal(sessions.length, 1, externalError);
        assert.equal(sessions[0].config.type, 'ws');
        await configure(sessions[0], 'attach');
        assert.equal((await topFrame(sessions[0])).frame.line, 3);
        launched.adapter.dispose();
        await eventually(() => launchChild.exitCode !== null || launchChild.signalCode !== null, 'VSCode stop did not terminate its own WS process', 10000);
        assert.equal(externalChild.exitCode, null, 'stopping one process must not terminate another session');
        const independent = await topFrame(sessions[0]);
        await request(sessions[0], 'continue', { threadId: independent.threadId });
        await eventually(() => externalChild.exitCode !== null, 'independent WS did not finish', 10000);
        assert.equal(externalChild.exitCode, 0, externalError);
        assert.match(externalOutput, /WS_DEBUG_SOURCE_OK\s+8/);
        assert.equal(errors.length, 0, errors.join('\n'));
    } finally {
        for (const child of [launchChild, externalChild]) if (child && child.exitCode === null && child.signalCode === null) {
            child.kill('SIGTERM'); await new Promise(resolve => child.once('exit', resolve));
        }
        await controller.dispose();
        await fs.rm(directory, { recursive: true, force: true });
    }
});

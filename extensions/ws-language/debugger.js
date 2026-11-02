'use strict';

const path = require('node:path');
const fs = require('node:fs');
const crypto = require('node:crypto');
const { spawn } = require('node:child_process');
const { runCompiler } = require('./compiler');
// The offline packager embeds these shared files. A source checkout reuses
// the optional Lua compatibility extension's implementation directly.
const support = fs.existsSync(path.join(__dirname, 'debug/hub.js')) ? './debug/hub' : '../ws-lua-debug/hub';
const { acquireDebugHub } = require(support);

const CONNECT_TIMEOUT = 10000;
const MAX_LAUNCHES = 32;
const MAX_LAUNCH_OUTPUT = 2 * 1024 * 1024;

function workspaceFor(vscode, configuration) {
    const folders = vscode.workspace.workspaceFolders || [];
    return folders.find(folder => {
        const relative = path.relative(folder.uri.fsPath, configuration);
        return relative === '' || (!relative.startsWith('..' + path.sep) && relative !== '..' && !path.isAbsolute(relative));
    }) || folders[0];
}

function launchSettings(vscode, folder, configuration) {
    if (!vscode.workspace.isTrusted) throw new Error('Trust this workspace before launching WS');
    if (folder && folder.uri.scheme && folder.uri.scheme !== 'file') throw new Error('WS launch requires a local workspace');
    const program = configuration.wsProgram;
    if (typeof program !== 'string' || !/\.(?:ws|lua)$/.test(program) || program.includes('\0')) {
        throw new Error('wsProgram must name a trusted WS runtime configuration (.ws or .lua)');
    }
    if (!folder && !path.isAbsolute(program)) throw new Error('wsProgram must be absolute when no workspace is open');
    const base = folder?.uri.fsPath || path.dirname(program);
    const wsProgram = path.resolve(base, program);
    const cwd = path.resolve(base, configuration.cwd || path.dirname(wsProgram));
    const config = vscode.workspace.getConfiguration('wsLanguage', folder?.uri);
    const hasProject = typeof configuration.project === 'string' && configuration.project.length > 0;
    if (configuration.project !== undefined && !hasProject) throw new Error('project must be a nonempty directory path');
    const project = path.resolve(base, hasProject ? configuration.project : config.get('projectRoot', '') || '.');
    const buildBeforeLaunch = configuration.buildBeforeLaunch ?? hasProject;
    if (typeof buildBeforeLaunch !== 'boolean') throw new Error('buildBeforeLaunch must be boolean');
    const output = configuration.buildOutput ?? config.get('buildOutput', '');
    if (typeof output !== 'string') throw new Error('buildOutput must be a directory path');
    let executable = configuration.wsExecutable || config.get('compilerPath', 'ws');
    if (typeof executable !== 'string' || !executable.trim() || executable.includes('\0')) throw new Error('Invalid WS executable');
    if (!path.isAbsolute(executable) && /[\\/]/.test(executable)) {
        executable = path.resolve(configuration.wsExecutable ? cwd : project, executable);
    }
    return { wsProgram, executable, cwd, project, output, buildBeforeLaunch,
        profile: config.get('profile', 'server'), timeoutMs: config.get('timeoutMs', 30000) };
}

function createWsDebugger(vscode, options = {}) {
    const spawnProcess = options.spawnProcess || spawn;
    const compiler = options.compiler || runCompiler;
    const hubFactory = options.hubFactory || acquireDebugHub;
    const output = vscode.window.createOutputChannel('WS Debug');
    const launches = new Map();
    const byPid = new Map();
    const builds = new Set();
    let disposed = false;
    let disposePromise;
    const hub = hubFactory({
        id: 'ws-language', priority: 10,
        report: message => output.appendLine(message),
        onConnection(connection) {
            if (disposed || !vscode.workspace.isTrusted) return false;
            const { pid, configuration } = connection.identity;
            const record = byPid.get(pid);
            if (record) {
                record.connection = connection;
                clearTimeout(record.timer);
                record.resolve(connection);
                return true;
            }
            return vscode.debug.startDebugging(workspaceFor(vscode, configuration), {
                type: 'ws', request: 'attach', name: `ws ${pid} · ${path.basename(configuration) || 'runtime'}`,
                __wsConnection: connection.token,
            }, { compact: false, suppressDebugToolbar: false });
        },
    });

    async function start() {
        if (disposed || !vscode.workspace.isTrusted) throw new Error('Trust this workspace before accepting WS debug connections');
        const socket = vscode.workspace.getConfiguration('wsLanguage').get('debugSocketPath', '') ||
            vscode.workspace.getConfiguration('wsLuaDebug').get('socketPath', '');
        const result = await hub.start(socket || '');
        output.show(true);
        output.appendLine(`WS listener: ${result}`);
        output.appendLine('Start independent processes with: ws --debug-connect SOCKET --debug-wait CONFIG.ws');
        return result;
    }

    async function terminate(record) {
        if (record.stopping || record.exited) return;
        record.stopping = true;
        record.child.kill('SIGTERM');
        const force = setTimeout(() => { if (!record.exited) record.child.kill('SIGKILL'); }, 1000);
        force.unref?.();
        let deadline;
        try { await Promise.race([record.exitPromise, new Promise(resolve => { deadline = setTimeout(resolve, 2000); deadline.unref?.(); })]); }
        finally { clearTimeout(force); clearTimeout(deadline); }
    }

    function adapter(connection, record) {
        if (!record) return connection;
        return {
            onDidSendMessage: connection.onDidSendMessage,
            handleMessage(message) {
                connection.handleMessage(message);
                if (message.type === 'request' && message.command === 'disconnect') void terminate(record);
            },
            dispose() { connection.dispose(); void terminate(record); },
        };
    }

    async function launch(folder, configuration) {
        const settings = launchSettings(vscode, folder, configuration);
        if (launches.size >= MAX_LAUNCHES) throw new Error('WS launch limit (32) reached');
        if (!await vscode.workspace.saveAll(false)) throw new Error('Save source files before launching WS');
        if (settings.buildBeforeLaunch) {
            const request = compiler({ ...settings, command: 'build' });
            builds.add(request);
            try {
                const { result, stderr } = await request.promise;
                if (stderr) output.appendLine(stderr);
                if (!result.success) {
                    for (const diagnostic of result.diagnostics) output.appendLine(`${diagnostic.file}:${diagnostic.line}:${diagnostic.column}: ${diagnostic.message}`);
                    throw new Error('WS pre-launch build failed; see WS Debug output');
                }
                output.appendLine(`Build complete: ${result.output_directory || settings.project}`);
            } finally { builds.delete(request); }
        }
        if (disposed || !vscode.workspace.isTrusted) throw new Error('WS launch cancelled');
        const socketPath = await start();
        const token = crypto.randomUUID();
        const record = { token, settings, outputBytes: 0, exited: false };
        record.promise = new Promise((resolve, reject) => { record.resolve = resolve; record.reject = reject; });
        record.promise.catch(() => {}); // A cancelled VSCode launch may never ask for its adapter.
        launches.set(token, record);
        try {
            const child = spawnProcess(settings.executable,
                ['--debug-connect', socketPath, '--debug-wait', settings.wsProgram],
                { cwd: settings.cwd, shell: false, windowsHide: true, stdio: ['ignore', 'pipe', 'pipe'] });
            record.child = child;
            record.exitPromise = new Promise(resolve => {
                child.once('exit', (code, signal) => {
                    record.exited = true; clearTimeout(record.timer);
                    byPid.delete(child.pid); launches.delete(token);
                    if (!record.connection) record.reject(new Error(`WS exited before connecting (${signal || code})`));
                    output.appendLine(`ws ${child.pid}: exited (${signal || code})`); resolve();
                });
                child.once('error', error => {
                    record.exited = true; clearTimeout(record.timer);
                    byPid.delete(child.pid); launches.delete(token);
                    record.reject(error); resolve();
                });
            });
            if (Number.isInteger(child.pid)) byPid.set(child.pid, record);
            const append = chunk => {
                record.outputBytes += Buffer.byteLength(chunk);
                if (record.outputBytes <= MAX_LAUNCH_OUTPUT) output.append(chunk);
                else if (!record.outputTruncated) { record.outputTruncated = true; output.appendLine('\n[WS launch output truncated after 2 MiB]'); }
            };
            for (const stream of [child.stdout, child.stderr]) { stream.setEncoding('utf8'); stream.on('data', append); }
            record.timer = setTimeout(() => {
                record.reject(new Error('WS debug connection timed out'));
                void terminate(record);
            }, CONNECT_TIMEOUT);
            record.timer.unref?.();
            await new Promise((resolve, reject) => { child.once('spawn', resolve); child.once('error', reject); });
            return { ...configuration, __wsLaunchToken: token };
        } catch (error) {
            launches.delete(token); if (record.child) byPid.delete(record.child.pid);
            clearTimeout(record.timer); throw error;
        }
    }

    const reportError = async error => { output.appendLine(error.message); await vscode.window.showErrorMessage(`WS Debug: ${error.message}`); };
    const subscriptions = [output,
        vscode.commands.registerCommand('wsLanguage.startDebugListener', async () => { try { return await start(); } catch (error) { await reportError(error); } }),
        vscode.commands.registerCommand('wsLanguage.stopDebugListener', async () => {
            for (const request of builds) request.cancel();
            await Promise.all([...launches.values()].map(terminate));
            await hub.stop();
        }),
        vscode.debug.registerDebugConfigurationProvider('ws', {
            resolveDebugConfiguration(_folder, configuration) { return { ...configuration, type: 'ws', request: configuration.request || 'launch' }; },
            async resolveDebugConfigurationWithSubstitutedVariables(folder, configuration) {
                if (configuration.__wsConnection) return configuration;
                try {
                    if (configuration.request === 'attach') { await start(); return undefined; }
                    if (configuration.request !== 'launch') throw new Error('WS debugger supports launch or attach');
                    return await launch(folder, configuration);
                } catch (error) { if (!disposed && !error.cancelled) await reportError(error); return undefined; }
            },
        }),
        vscode.debug.registerDebugAdapterDescriptorFactory('ws', {
            async createDebugAdapterDescriptor(session) {
                if (session.configuration.__wsConnection) return new vscode.DebugAdapterInlineImplementation(hub.claim(session.configuration.__wsConnection));
                const record = launches.get(session.configuration.__wsLaunchToken);
                if (!record) throw new Error('WS launch is unavailable or has already ended');
                const connection = await record.promise;
                return new vscode.DebugAdapterInlineImplementation(adapter(hub.claim(connection.token), record));
            },
        }),
    ];
    return {
        listener: hub.listener, start,
        dispose() {
            if (disposePromise) return disposePromise;
            disposed = true;
            disposePromise = (async () => {
                for (const request of builds) request.cancel();
                await Promise.all([...launches.values()].map(terminate));
                for (const subscription of subscriptions) subscription.dispose();
                await hub.dispose();
            })();
            return disposePromise;
        },
    };
}

module.exports = { createWsDebugger, launchSettings, CONNECT_TIMEOUT };

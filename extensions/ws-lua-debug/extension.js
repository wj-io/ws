'use strict';

const vscode = require('vscode');
const path = require('node:path');
const { acquireDebugHub } = require('./hub');

let listener;
let output;
let hub;

function workspaceFor(configuration) {
    const folders = vscode.workspace.workspaceFolders || [];
    // Configuration is informational. No untrusted path is read or executed.
    return folders.find(folder => {
        const relative = path.relative(folder.uri.fsPath, configuration);
        return relative === '' || (!relative.startsWith('..' + path.sep) && relative !== '..' && !path.isAbsolute(relative));
    }) || folders[0];
}

function activate(context) {
    output = vscode.window.createOutputChannel('WS Lua Debug');
    hub = acquireDebugHub({
        id: 'ws-lua-debug', priority: 0,
        report: message => output.appendLine(message),
        onConnection: connection => {
            const { pid, configuration } = connection.identity;
            const label = path.basename(configuration) || 'runtime';
            output.appendLine(`Attaching ws ${pid}: ${configuration}`);
            return vscode.debug.startDebugging(workspaceFor(configuration), {
                type: 'ws-lua',
                request: 'attach',
                name: `ws ${pid} · ${label}`,
                __wsConnection: connection.token,
            }, { compact: false, suppressDebugToolbar: false });
        },
    });
    listener = hub.listener;
    const start = async () => {
        if (!vscode.workspace.isTrusted) throw new Error('Trust this workspace before accepting Lua debug connections');
        const configured = vscode.workspace.getConfiguration('wsLuaDebug').get('socketPath', '');
        const socketPath = await hub.start(configured || '');
        output.show(true);
        output.appendLine(`Start ws: ws --debug-connect '${socketPath.replace(/'/g, "'\\''")}' --debug-wait CONFIG.lua`);
        return socketPath;
    };
    context.subscriptions.push(output,
        vscode.commands.registerCommand('wsLuaDebug.startListener', async () => {
            try { return await start(); } catch (error) { await vscode.window.showErrorMessage(`WS Lua Debug: ${error.message}`); }
        }),
        vscode.commands.registerCommand('wsLuaDebug.stopListener', async () => listener.stop()),
        vscode.debug.registerDebugAdapterDescriptorFactory('ws-lua', {
            createDebugAdapterDescriptor(session) {
                return new vscode.DebugAdapterInlineImplementation(hub.claim(session.configuration.__wsConnection));
            },
        }),
        vscode.debug.registerDebugConfigurationProvider('ws-lua', {
            async resolveDebugConfiguration(_folder, configuration) {
                if (configuration.__wsConnection) return configuration;
                // F5 starts only the listener. Real ws processes connect from
                // their terminals and each creates a separate attach session.
                try { await start(); } catch (error) { await vscode.window.showErrorMessage(`WS Lua Debug: ${error.message}`); }
                return undefined;
            },
        }),
    );
    return { listener };
}

async function deactivate() {
    if (hub) await hub.dispose();
    hub = undefined;
    listener = undefined;
}

module.exports = { activate, deactivate };

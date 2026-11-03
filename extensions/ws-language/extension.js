'use strict';

const vscode = require('vscode');
const { createController } = require('./controller');
const { sdkDirectory } = require('./sdk');
const { registerNavigationProviders } = require('./navigation');
const { createWsDebugger } = require('./debugger');
let controller;
let debuggerController;

function activate(context) {
    controller = createController(vscode, undefined, sdkDirectory(context.extensionPath));
    debuggerController = createWsDebugger(vscode);
    context.subscriptions.push(controller, debuggerController, ...registerNavigationProviders(vscode, context.extensionPath));
    return controller;
}

async function deactivate() {
    controller?.dispose(); controller = undefined;
    await debuggerController?.dispose(); debuggerController = undefined;
}

module.exports = { activate, deactivate };

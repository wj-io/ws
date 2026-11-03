'use strict';

const path = require('node:path');
const fs = require('node:fs/promises');
const { runCompiler, inside, defaultWorkspaceBinary } = require('./compiler');

function utf16Column(text, line, byteColumn) {
    const value = text.split(/\r?\n/)[line - 1] || '';
    let bytes = 0;
    let units = 0;
    for (const character of value) {
        const count = Buffer.byteLength(character);
        if (bytes + count > byteColumn - 1) break;
        bytes += count;
        units += character.length;
    }
    return units;
}

function createController(vscode, runner = runCompiler, sdkRoot) {
    const diagnostics = vscode.languages.createDiagnosticCollection('ws');
    const output = vscode.window.createOutputChannel('WS Language');
    const generatorOutput = vscode.window.createOutputChannel('WS Generation');
    const generators = new Set();
    const jobs = new Map();
    const groups = new Map();
    let disposed = false;

    function workspaceExecutable(configuration) {
        if (!vscode.workspace.isTrusted) throw new Error('Trust this workspace before selecting its WS executable');
        const program = configuration?.wsProgram;
        const document = vscode.window.activeTextEditor?.document;
        const folders = vscode.workspace.workspaceFolders || [];
        const scoped = typeof program === 'string' && /^\$\{workspaceFolder:([^}]+)\}(?:[\\/]|$)/.exec(program);
        const absolute = typeof program === 'string' && path.isAbsolute(program);
        const selected = scoped ? folders.find(folder => folder.name === scoped[1]) :
            absolute ? vscode.workspace.getWorkspaceFolder(vscode.Uri.file(program)) : undefined;
        // Command variables receive the original, unsubstituted launch object.
        // Do not silently borrow another root's binary for an ambiguous launch.
        if (program && folders.length > 1 && !selected) throw new Error('A multi-root WS launch needs a scoped ${workspaceFolder:NAME} in wsProgram or an explicit wsExecutable');
        const folder = selected || (document && vscode.workspace.getWorkspaceFolder(document.uri)) || folders[0];
        if (!folder || folder.uri.scheme !== 'file') throw new Error('Open a local workspace folder to select its WS executable');
        return defaultWorkspaceBinary(folder.uri.fsPath);
    }

    function refreshDiagnostics() {
        diagnostics.clear();
        const combined = new Map();
        for (const group of groups.values()) for (const [file, values] of group) {
            combined.set(file, [...(combined.get(file) || []), ...values]);
        }
        for (const [file, values] of combined) diagnostics.set(vscode.Uri.file(file), values);
    }

    function settingsFor(document, folderOverride) {
        if (!vscode.workspace.isTrusted) throw new Error('Trust this workspace before running the WS compiler');
        const folder = folderOverride || (document && vscode.workspace.getWorkspaceFolder(document.uri)) ||
            (vscode.workspace.workspaceFolders || [])[0];
        if (!folder || folder.uri.scheme !== 'file') throw new Error('Open a local workspace folder to use the WS compiler');
        const config = vscode.workspace.getConfiguration('wsLanguage', document?.uri || folder.uri);
        const project = path.resolve(folder.uri.fsPath, config.get('projectRoot', '') || '.');
        const executable = config.get('compilerPath', 'ws');
        const outputDirectory = config.get('buildOutput', '');
        const configuredProfile = config.get('profile', 'server');
        const profile = /\.gen\.ws$/.test(document?.uri.fsPath || '') && configuredProfile !== 'script' ? 'gen' : configuredProfile;
        const timeoutMs = Math.max(1000, Math.min(300000, config.get('timeoutMs', 30000)));
        const debounceMs = Math.max(100, Math.min(10000, config.get('debounceMs', 500)));
        const generatorTimeoutMs = Math.max(100, Math.min(3600000, config.get('generatorTimeoutMs', 30000)));
        const generatorMemoryMb = Math.max(16, Math.min(1024, config.get('generatorMemoryMb', 128)));
        return { project, executable, output: outputDirectory, profile, timeoutMs, debounceMs, sdkRoot, generatorTimeoutMs, generatorMemoryMb, checkOnSave: config.get('checkOnSave', true) };
    }

    function validDocument(document) {
        return document && document.languageId === 'ws' && document.uri.scheme === 'file' && /\.(?:ws|wd)$/.test(document.uri.fsPath);
    }

    function invalidate(project, clear = true) {
        const old = jobs.get(project);
        if (old) {
            clearTimeout(old.timer);
            old.request?.cancel();
            jobs.delete(project);
        }
        if (clear) { groups.delete(project); refreshDiagnostics(); }
    }

    async function publish(result, settings, current) {
        const group = new Map();
        const files = new Map();
        for (const item of result.diagnostics) {
            if (!files.has(item.file)) files.set(item.file, await fs.readFile(item.file, 'utf8').catch(() => ''));
            if (!current()) return;
            const text = files.get(item.file);
            const startLine = item.line - 1;
            const endLine = (item.end_line || item.line) - 1;
            const start = utf16Column(text, item.line, item.column);
            const end = item.end_column ? utf16Column(text, endLine + 1, item.end_column) : start + 1;
            const range = new vscode.Range(startLine, start, endLine, Math.max(endLine === startLine ? start + 1 : 0, end));
            const level = { error: vscode.DiagnosticSeverity.Error, warning: vscode.DiagnosticSeverity.Warning, info: vscode.DiagnosticSeverity.Information }[item.severity];
            const diagnostic = new vscode.Diagnostic(range, item.message, level);
            diagnostic.source = 'ws';
            if (item.code) diagnostic.code = item.code;
            group.set(item.file, [...(group.get(item.file) || []), diagnostic]);
        }
        if (current()) { groups.set(settings.project, group); refreshDiagnostics(); }
    }

    async function perform(command, settings, document, explicit) {
        invalidate(settings.project);
        const job = {};
        jobs.set(settings.project, job);
        const current = () => !disposed && vscode.workspace.isTrusted && jobs.get(settings.project) === job &&
            (!document || (!document.isDirty && !document.isClosed));
        try {
            if (!current()) return;
            job.request = runner({ ...settings, command, file: command === 'check' ? document.uri.fsPath : undefined });
            const { result, stderr } = await job.request.promise;
            if (!current()) return;
            if (stderr.trim()) output.appendLine(stderr.trim());
            await publish(result, settings, current);
            if (!current()) return;
            output.appendLine(`${command}: ${result.success ? 'success' : 'failed'} (${result.diagnostics.length} diagnostic(s)) · ${settings.project}`);
            if (command === 'build' && result.success && result.output_directory) output.appendLine(`Lua output: ${result.output_directory}`);
            if (explicit) output.show(true);
            return result;
        } catch (error) {
            if (error.cancelled || !current()) return;
            output.appendLine(`WS compiler: ${error.message}`);
            if (explicit) await vscode.window.showErrorMessage(`WS Language: ${error.message}`);
        } finally {
            if (jobs.get(settings.project) === job) jobs.delete(settings.project);
        }
    }

    function schedule(document) {
        if (!validDocument(document) || document.isDirty || disposed || !vscode.workspace.isTrusted) return;
        try {
            const settings = settingsFor(document);
            if (!settings.checkOnSave || !inside(settings.project, document.uri.fsPath)) return;
            invalidate(settings.project);
            const job = {};
            job.timer = setTimeout(() => {
                if (jobs.get(settings.project) === job && !document.isDirty && !document.isClosed) perform('check', settings, document, false);
            }, settings.debounceMs);
            jobs.set(settings.project, job);
        } catch (error) { output.appendLine(`WS compiler: ${error.message}`); }
    }

    async function check() {
        try {
            const document = vscode.window.activeTextEditor?.document;
            if (!validDocument(document)) throw new Error('Open a saved local .ws implementation or .wd declaration before checking');
            const settings = settingsFor(document);
            if (document.isDirty && !await document.save()) throw new Error('The document must be saved before checking');
            return await perform('check', settings, document, true);
        } catch (error) { await vscode.window.showErrorMessage(`WS Language: ${error.message}`); }
    }

    async function build() {
        try {
            const document = vscode.window.activeTextEditor?.document;
            let folder;
            const folders = vscode.workspace.workspaceFolders || [];
            if (!document && folders.length > 1) {
                const choice = await vscode.window.showQuickPick(folders.map(value => ({ label: value.name, folder: value })), { placeHolder: 'Select the WS project to build' });
                if (!choice) return;
                folder = choice.folder;
            }
            const settings = settingsFor(document, folder);
            // Opening a generator changes only check diagnostics. The ordinary
            // build command must not publish a generator-profile artifact.
            settings.profile = vscode.workspace.getConfiguration('wsLanguage', document?.uri || folder?.uri).get('profile', 'server');
            if (!await vscode.workspace.saveAll(false)) throw new Error('Save all project files before building');
            return await perform('build', settings, undefined, true);
        } catch (error) { await vscode.window.showErrorMessage(`WS Language: ${error.message}`); }
    }

    async function generatorRequest(settings, file, mode) {
        const request = runner({ ...settings, command: 'gen', file, genMode: mode,
            timeoutMs: (settings.generatorTimeoutMs + 11000) * 128 + 10000 });
        generators.add(request);
        try { return await request.promise; } finally { generators.delete(request); }
    }

    async function generate(currentFile) {
        try {
            if (generators.size) throw new Error('A WS generation request is already active; stop it before starting another');
            const document = vscode.window.activeTextEditor?.document;
            const settings = settingsFor(document);
            let file;
            if (currentFile) {
                if (!validDocument(document) || !/\.ws$/.test(document.uri.fsPath)) throw new Error('Open a local .ws source with --ws:gen directives or a legacy *.gen.ws tool');
                file = document.uri.fsPath;
            } else {
                const { result } = await generatorRequest(settings, undefined, 'list');
                if (!result.success) throw new Error(result.diagnostics.map(item => item.message).join('\n') || 'Generator discovery failed');
                const entries = Array.isArray(result.entries) ? result.entries : [];
                if (!entries.length) { await vscode.window.showInformationMessage('No WS generators found in this project'); return; }
                const files = new Map();
                for (const entry of entries) {
                    if (!files.has(entry.entry)) files.set(entry.entry, { label: entry.entry, description: entry.module || 'standalone', entry, count: 0 });
                    files.get(entry.entry).count++;
                }
                const choice = await vscode.window.showQuickPick([...files.values()].map(item => ({ ...item, detail: `${item.count} generation job(s) in this source` })), { placeHolder: 'Select a WS source and run its generation jobs' });
                if (!choice) return;
                file = path.resolve(settings.project, choice.entry.entry);
            }
            if (disposed || !vscode.workspace.isTrusted) return;
            if (!await vscode.workspace.saveAll(false)) throw new Error('Save source files before running a WS generator');
            generatorOutput.show(true);
            const { result, stderr } = await generatorRequest(settings, file, 'run');
            if (stderr) generatorOutput.appendLine(stderr);
            for (const item of result.diagnostics) generatorOutput.appendLine(`${item.file}:${item.line}:${item.column}: ${item.message}`);
            for (const entry of result.entries || []) {
                generatorOutput.appendLine(`${entry.status} ${entry.entry} [${entry.module}]`);
                if (entry.stdout) generatorOutput.appendLine(entry.stdout);
                if (entry.stderr) generatorOutput.appendLine(entry.stderr);
                if (entry.stdout_truncated || entry.stderr_truncated) generatorOutput.appendLine('[generator output truncated]');
            }
            generatorOutput.appendLine(result.success ? 'Generation succeeded' : 'Generation failed; later tools were not run');
            return result;
        } catch (error) {
            if (disposed) return;
            if (error.cancelled) { generatorOutput.appendLine('Generation cancelled'); return; }
            generatorOutput.appendLine(error.message);
            await vscode.window.showErrorMessage(`WS Generation: ${error.message}`);
        }
    }

    const subscriptions = [diagnostics, output, generatorOutput,
        vscode.commands.registerCommand('wsLanguage.defaultExecutable', workspaceExecutable),
        vscode.commands.registerCommand('wsLanguage.check', check),
        vscode.commands.registerCommand('wsLanguage.build', build),
        vscode.commands.registerCommand('wsLanguage.runCurrentGenerator', () => generate(true)),
        vscode.commands.registerCommand('wsLanguage.runGenerator', () => generate(false)),
        vscode.commands.registerCommand('wsLanguage.stopGenerator', () => { for (const request of generators) request.cancel(); }),
        vscode.workspace.onDidSaveTextDocument(schedule),
        vscode.workspace.onDidOpenTextDocument(schedule),
        vscode.workspace.onDidChangeTextDocument(event => {
            if (!validDocument(event.document)) return;
            try { invalidate(settingsFor(event.document).project); } catch { /* untrusted/virtual workspaces never spawn */ }
        }),
        vscode.workspace.onDidCloseTextDocument(document => {
            if (!validDocument(document)) return;
            try { invalidate(settingsFor(document).project); } catch { /* same guard as above */ }
        }),
        vscode.workspace.onDidChangeConfiguration(event => {
            if (event.affectsConfiguration('wsLanguage')) {
                for (const project of [...jobs.keys()]) invalidate(project);
                groups.clear(); refreshDiagnostics();
                for (const document of vscode.workspace.textDocuments) schedule(document);
            }
        }),
    ];
    for (const document of vscode.workspace.textDocuments) schedule(document);
    return {
        check, build, schedule, diagnostics,
        dispose() {
            if (disposed) return;
            disposed = true;
            for (const request of generators) request.cancel();
            for (const project of [...jobs.keys()]) invalidate(project);
            for (const subscription of subscriptions) subscription.dispose();
        },
    };
}

module.exports = { createController, utf16Column };

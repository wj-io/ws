'use strict';

const path = require('node:path');
const fs = require('node:fs');
const os = require('node:os');
const { spawn } = require('node:child_process');

const MAX_OUTPUT = 2 * 1024 * 1024;
const MAX_STDERR = 128 * 1024;
const SDK_MODULE_NAME = /^[A-Za-z_][A-Za-z0-9_]*(?:\.[A-Za-z_][A-Za-z0-9_]*)*$/;

function hostBuildPlatform(platform = os.platform(), architecture = os.arch()) {
    const system = { darwin: 'macos', macos: 'macos', linux: 'linux' }[platform];
    const machine = { arm64: 'arm64', aarch64: 'arm64', x64: 'x86_64', x86_64: 'x86_64', amd64: 'x86_64' }[architecture];
    if (typeof system !== 'string' || typeof machine !== 'string') throw new Error('Automatic WS binary selection requires a supported macOS/Linux arm64 or x86_64 host; set an explicit WS executable');
    return system + '-' + machine;
}

function defaultWorkspaceBinary(workspace, platform, architecture) {
    if (typeof workspace !== 'string' || !path.isAbsolute(workspace) || workspace.includes('\0')) throw new Error('WS workspace directory must be absolute');
    return path.join(workspace, 'build', hostBuildPlatform(platform, architecture), 'bin', 'ws');
}

function safeSdkPath(relative) {
    return typeof relative === 'string' && relative.endsWith('.wd') &&
        /^[A-Za-z0-9_./-]+$/.test(relative) &&
        relative.split('/').every(part => part && part !== '.' && part !== '..');
}

function normalizeSdkIndex(value) {
    if (!value || typeof value !== 'object' || !value.modules) throw new Error('SDK index has no modules');
    const original = Array.isArray(value.modules) ? value.modules : Object.entries(value.modules).map(([name, item]) => ({ name, ...item }));
    if (!original.length) throw new Error('SDK index has no modules');
    const names = new Set(); const paths = new Set(); const spellings = new Set();
    const modules = original.map(module => {
        const name = module?.name || module?.module;
        if (typeof name !== 'string' || !SDK_MODULE_NAME.test(name) || names.has(name.toLowerCase())) throw new Error('SDK index has an invalid or duplicate module name');
        if (!safeSdkPath(module.path) || spellings.has(module.path.toLowerCase())) throw new Error('SDK index has an unsafe or conflicting declaration path');
        names.add(name.toLowerCase()); paths.add(module.path); spellings.add(module.path.toLowerCase());
        const apis = module.apis || module.entries || (value.apis || []).filter(api => api.module === name);
        if (!Array.isArray(apis)) throw new Error('SDK index has invalid members');
        return { ...module, name, apis };
    });
    const apiNames = new Set();
    for (const module of modules) for (const api of module.apis) {
        if (!api || typeof api.name !== 'string' || !api.name || apiNames.has(api.name) ||
            (api.member !== undefined && !/^[A-Za-z_]\w*$/.test(api.member)) ||
            (api.path !== undefined && !paths.has(api.path)) ||
            (api.line !== undefined && (!Number.isSafeInteger(api.line) || api.line < 1))) throw new Error('SDK API index has a duplicate member or unregistered declaration target');
        apiNames.add(api.name);
    }
    return modules;
}

function inside(directory, file) {
    const relative = path.relative(directory, file);
    return relative === '' || (relative !== '..' && !relative.startsWith('..' + path.sep) && !path.isAbsolute(relative));
}

function invocation({ command, project, file, executable = 'ws', output = '', profile = 'server', genMode = 'run', generatorTimeoutMs = 30000, generatorMemoryMb = 128 }) {
    if (!['check', 'build', 'gen'].includes(command)) throw new Error('Unsupported WS command');
    if (!path.isAbsolute(project)) throw new Error('WS project directory must be absolute');
    if (file && (!path.isAbsolute(file) || !inside(project, file))) throw new Error('WS file must be inside the project directory');
    if (typeof executable !== 'string' || !executable.trim() || executable.includes('\0')) throw new Error('Invalid WS compiler path');
    if (!['server', 'test', 'gen', 'script'].includes(profile)) throw new Error('WS compiler profile must be server, test, script or gen');
    const args = [command, '--json', '--project', project];
    if (command === 'gen') {
        if (!['list', 'check', 'run'].includes(genMode)) throw new Error('Invalid WS generator mode');
        if (genMode !== 'run') args.push('--' + genMode);
        args.push('--timeout-ms', String(generatorTimeoutMs), '--memory-mb', String(generatorMemoryMb));
    } else if (profile === 'test') args.push('--test');
    else if (profile === 'gen') args.push('--gen');
    else if (profile === 'script') args.push('--script');
    if (command === 'build' && output) args.push('--out', path.resolve(project, output));
    if (file) { if (command === 'gen') args.push('--path'); args.push(file); }
    // A bare name uses PATH. Relative paths containing separators are resolved
    // against the project, without shell expansion or interpolation.
    if (!path.isAbsolute(executable) && /[\\/]/.test(executable)) executable = path.resolve(project, executable);
    return { executable, args, options: { cwd: project, shell: false, windowsHide: true, stdio: ['ignore', 'pipe', 'pipe'] } };
}

function sdkDiagnosticFile(file, sdkRoot) {
    const relative = file.slice('@sdk/'.length);
    if (!file.startsWith('@sdk/') || !sdkRoot || !safeSdkPath(relative)) {
        throw new Error('WS compiler returned an unsafe or unresolved SDK diagnostic path');
    }
    try {
        const root = fs.realpathSync(sdkRoot);
        const index = JSON.parse(fs.readFileSync(path.join(root, 'index.json'), 'utf8'));
        const registered = normalizeSdkIndex(index);
        if (!registered.some(module => module.path === relative)) throw new Error('unregistered SDK declaration');
        const expected = path.resolve(root, relative);
        const resolved = fs.realpathSync(expected);
        if (!inside(root, resolved) || expected !== resolved || !fs.statSync(resolved).isFile()) throw new Error('outside SDK');
        return resolved;
    } catch {
        throw new Error(`WS compiler SDK diagnostic declaration is unavailable: ${relative}`);
    }
}

function parseResult(stdout, code, project, sdkRoot, generation = false) {
    let result;
    try { result = JSON.parse(stdout); } catch { throw new Error('WS compiler did not return valid JSON'); }
    if (!result || result.schema_version !== 1 || (result.column_encoding !== undefined && result.column_encoding !== 'utf8') ||
        typeof result.success !== 'boolean' || !Array.isArray(result.diagnostics)) {
        throw new Error('Unsupported WS compiler diagnostic protocol (expected schema_version 1)');
    }
    if (!(generation ? [0, 1, 2, 130, 143] : [0, 1]).includes(code) || result.success !== (code === 0)) throw new Error('WS compiler failed or returned an inconsistent exit status');
    for (const item of result.diagnostics) {
        if (!item || typeof item.message !== 'string' || typeof item.file !== 'string' || !item.file ||
            !Number.isSafeInteger(item.line) || item.line < 1 || !Number.isSafeInteger(item.column) || item.column < 1 ||
            !['error', 'warning', 'info'].includes(item.severity) ||
            (item.code !== undefined && typeof item.code !== 'string') ||
            (item.end_line !== undefined && (!Number.isSafeInteger(item.end_line) || item.end_line < item.line)) ||
            (item.end_column !== undefined && (!Number.isSafeInteger(item.end_column) || item.end_column < 1))) {
            throw new Error('Invalid WS compiler diagnostic');
        }
        const sdkDiagnostic = item.file.startsWith('@sdk/');
        if (sdkDiagnostic) item.file = sdkDiagnosticFile(item.file, sdkRoot);
        else if (item.file.startsWith('@')) throw new Error('WS compiler returned an unknown virtual diagnostic path');
        else item.file = path.resolve(project, item.file);
        if (!sdkDiagnostic && !inside(project, item.file)) throw new Error('WS compiler returned an out-of-project diagnostic');
    }
    return result;
}

function runCompiler(settings, spawnProcess = spawn) {
    const { executable, args, options } = invocation(settings);
    const child = spawnProcess(executable, args, options);
    let stopped = false;
    let failure;
    let forceTimer;
    let stdout = '';
    let stderr = '';
    let bytes = 0;
    let errorBytes = 0;
    const maxOutput = settings.command === 'gen' ? 8 * MAX_OUTPUT : MAX_OUTPUT;
    const stop = reason => {
        if (stopped) return;
        stopped = true;
        failure = reason;
        child.kill('SIGTERM');
        forceTimer = setTimeout(() => child.kill('SIGKILL'), settings.command === 'gen' ? 3000 : 1000);
        forceTimer.unref?.();
    };
    const promise = new Promise((resolve, reject) => {
        const timer = setTimeout(() => stop(new Error('WS compiler timed out')), settings.timeoutMs || 30000);
        timer.unref?.();
        const cleanup = () => { clearTimeout(timer); clearTimeout(forceTimer); };
        child.stdout.setEncoding('utf8');
        child.stderr.setEncoding('utf8');
        child.stdout.on('data', chunk => {
            bytes += Buffer.byteLength(chunk);
            if (bytes > maxOutput) stop(new Error(`WS tool output exceeds ${maxOutput / 1024 / 1024} MiB`));
            else stdout += chunk;
        });
        child.stderr.on('data', chunk => {
            errorBytes += Buffer.byteLength(chunk);
            if (errorBytes > MAX_STDERR) stop(new Error('WS compiler stderr exceeds 128 KiB'));
            else stderr += chunk;
        });
        child.on('error', error => { cleanup(); reject(error); });
        child.on('close', (code, signal) => {
            cleanup();
            if (failure) { reject(failure); return; }
            if (signal) { reject(new Error(`WS compiler terminated: ${signal}`)); return; }
            if (code === 2 && settings.command !== 'gen') {
                let message = stderr.trim();
                try {
                    const report = JSON.parse(stdout);
                    if (report.schema_version === 1 && report.success === false && Array.isArray(report.diagnostics)) {
                        message = report.diagnostics.slice(0, 8).filter(value => typeof value.message === 'string')
                            .map(value => `${typeof value.code === 'string' ? value.code + ': ' : ''}${value.message}`).join('\n') || message;
                    }
                } catch { /* Invocation failures may come from a non-WS executable. */ }
                reject(new Error(message || 'WS compiler invocation failed')); return;
            }
            try { resolve({ result: parseResult(stdout, code, settings.project, settings.sdkRoot, settings.command === 'gen'), stderr }); }
            catch (error) { reject(error); }
        });
    });
    return { promise, cancel: () => stop(Object.assign(new Error('WS compiler request cancelled'), { cancelled: true })) };
}

module.exports = { invocation, parseResult, runCompiler, inside, sdkDiagnosticFile, normalizeSdkIndex, safeSdkPath, SDK_MODULE_NAME, hostBuildPlatform, defaultWorkspaceBinary, MAX_OUTPUT, MAX_STDERR };

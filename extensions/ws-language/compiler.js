'use strict';

const path = require('node:path');
const fs = require('node:fs');
const { spawn } = require('node:child_process');

const MAX_OUTPUT = 2 * 1024 * 1024;
const MAX_STDERR = 128 * 1024;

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
    if (!sdkRoot || !relative.startsWith('ws/') || !relative.endsWith('.wd') ||
        !/^[A-Za-z0-9_./-]+$/.test(relative) || relative.split('/').some(part => !part || part === '.' || part === '..')) {
        throw new Error('WS compiler returned an unsafe or unresolved SDK diagnostic path');
    }
    try {
        const root = fs.realpathSync(sdkRoot);
        const resolved = fs.realpathSync(path.resolve(root, relative));
        if (!inside(root, resolved) || !fs.statSync(resolved).isFile()) throw new Error('outside SDK');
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
        if (item.file.startsWith('@sdk/')) item.file = sdkDiagnosticFile(item.file, sdkRoot);
        else if (item.file.startsWith('@')) throw new Error('WS compiler returned an unknown virtual diagnostic path');
        else item.file = path.resolve(project, item.file);
        if (!inside(project, item.file) && !item.file.endsWith('.wd')) throw new Error('WS compiler returned an out-of-project diagnostic');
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

module.exports = { invocation, parseResult, runCompiler, inside, sdkDiagnosticFile, MAX_OUTPUT, MAX_STDERR };

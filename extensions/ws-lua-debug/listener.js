'use strict';

const fs = require('node:fs');
const net = require('node:net');
const os = require('node:os');
const path = require('node:path');
const crypto = require('node:crypto');
const { TextDecoder } = require('node:util');

const MAX_HEADER = 8192;
const MAX_BODY = 1024 * 1024;
const MAX_PENDING_BYTES = 2 * MAX_BODY;
const MAX_CONNECTIONS = 32;
const HANDSHAKE_TIMEOUT_MS = 10000;

function defaultSocketPath() {
    const uid = typeof process.getuid === 'function' ? process.getuid() : 'user';
    return path.join(os.tmpdir(), `ws-lua-debug-${uid}.sock`);
}

function decodeJson(bytes) {
    return JSON.parse(new TextDecoder('utf-8', { fatal: true }).decode(bytes));
}

function frame(message) {
    const body = Buffer.from(JSON.stringify(message), 'utf8');
    if (body.length > MAX_BODY) throw new Error('DAP message exceeds 1 MiB');
    return Buffer.concat([Buffer.from(`Content-Length: ${body.length}\r\n\r\n`), body]);
}

/** Bounded, fragmentation-safe DAP parser. Business stdout never enters it. */
class DapParser {
    constructor(receive) {
        this.receive = receive;
        this.buffer = Buffer.alloc(0);
        this.expected = null;
    }

    push(bytes) {
        // Bound every copy even when a peer supplies an oversized single chunk.
        for (let offset = 0; offset < bytes.length;) {
            const length = Math.min(65536, bytes.length - offset);
            this.buffer = Buffer.concat([this.buffer, bytes.subarray(offset, offset + length)]);
            offset += length;
            this.drain();
            if (this.buffer.length > MAX_BODY + MAX_HEADER) throw new Error('DAP input buffer exceeded');
        }
    }

    drain() {
        while (true) {
            if (this.expected === null) {
                const end = this.buffer.indexOf('\r\n\r\n');
                if (end < 0) {
                    if (this.buffer.length > MAX_HEADER) throw new Error('DAP header exceeds 8 KiB');
                    return;
                }
                if (end + 4 > MAX_HEADER) throw new Error('DAP header exceeds 8 KiB');
                const header = this.buffer.subarray(0, end).toString('latin1');
                const lengths = [];
                for (const line of header.split('\r\n')) {
                    const match = /^([A-Za-z-]+):\s*(.*?)\s*$/.exec(line);
                    if (!match) throw new Error('Malformed DAP header');
                    if (match[1].toLowerCase() === 'content-length') lengths.push(match[2]);
                }
                if (lengths.length !== 1 || !/^[0-9]+$/.test(lengths[0])) throw new Error('Invalid DAP Content-Length');
                this.expected = Number(lengths[0]);
                if (!Number.isSafeInteger(this.expected) || this.expected < 2 || this.expected > MAX_BODY) {
                    throw new Error('DAP body must be between 2 bytes and 1 MiB');
                }
                this.buffer = this.buffer.subarray(end + 4);
            }
            if (this.buffer.length < this.expected) return;
            const message = decodeJson(this.buffer.subarray(0, this.expected));
            this.buffer = this.buffer.subarray(this.expected);
            this.expected = null;
            if (!message || !Number.isSafeInteger(message.seq) || message.seq < 0 ||
                !['request', 'response', 'event'].includes(message.type)) throw new Error('Invalid DAP message');
            this.receive(message);
        }
    }
}

/** An inline debug adapter owns exactly one ws connection. */
class DebugConnection {
    constructor(socket, identity, report, closed) {
        this.socket = socket;
        this.identity = identity;
        this.token = crypto.randomUUID();
        this.report = report;
        this.closedCallback = closed;
        this.subscribers = new Set();
        this.pending = [];
        this.pendingBytes = 0;
        this.ended = false;
        this.claimed = false;
        this.parser = new DapParser(message => this.deliver(message));
        this.onDidSendMessage = (listener, thisArg, disposables) => {
            const callback = thisArg ? listener.bind(thisArg) : listener;
            this.subscribers.add(callback);
            const disposable = { dispose: () => this.subscribers.delete(callback) };
            if (disposables) disposables.push(disposable);
            queueMicrotask(() => {
                if (!this.subscribers.has(callback)) return;
                const pending = this.pending;
                this.pending = [];
                this.pendingBytes = 0;
                for (const message of pending) callback(message);
            });
            return disposable;
        };
    }

    deliver(message) {
        if (this.subscribers.size) {
            for (const listener of this.subscribers) listener(message);
        } else {
            this.pendingBytes += Buffer.byteLength(JSON.stringify(message));
            if (this.pendingBytes > MAX_PENDING_BYTES || this.pending.length >= 1024) throw new Error('Unclaimed DAP queue exceeded');
            this.pending.push(message);
        }
    }

    receive(bytes) {
        if (!this.ended) this.parser.push(bytes);
    }

    handleMessage(message) {
        if (this.ended) return;
        try {
            const bytes = frame(message);
            if (this.socket.writableLength + bytes.length > MAX_PENDING_BYTES) throw new Error('DAP output queue exceeded');
            this.socket.write(bytes);
        } catch (error) {
            this.report(`ws ${this.identity.pid}: ${error.message}`);
            this.dispose();
        }
    }

    end(reason) {
        if (this.ended) return;
        this.ended = true;
        this.closedCallback(this);
        if (reason) this.report(`ws ${this.identity.pid}: ${reason}`);
        // Socket loss detaches on the runtime side and resumes a paused ws.
        this.pending = [];
        this.pendingBytes = 0;
        this.deliver({ seq: 0, type: 'event', event: 'terminated' });
    }

    dispose() {
        if (!this.ended) this.socket.destroy();
        this.end();
        this.subscribers.clear();
        this.pending = [];
        this.pendingBytes = 0;
    }
}

class DebugListener {
    constructor(options) {
        this.onConnection = options.onConnection;
        this.report = options.report || (() => {});
        this.server = undefined;
        this.socketPath = undefined;
        this.identity = undefined;
        this.connections = new Set();
        this.pending = new Map();
        this.rawSockets = new Set();
        this.stopping = false;
    }

    async start(socketPath = defaultSocketPath()) {
        if (this.starting) return this.starting;
        this.starting = this.startOnce(socketPath);
        try { return await this.starting; } finally { this.starting = undefined; }
    }

    async startOnce(socketPath) {
        if (this.server) return this.socketPath;
        if (process.platform === 'win32') throw new Error('WS debugging currently requires macOS or Linux Unix sockets');
        if (!path.isAbsolute(socketPath) || socketPath.includes('\0') || Buffer.byteLength(socketPath) > 103) {
            throw new Error('Listener socket path must be absolute and at most 103 UTF-8 bytes');
        }
        try {
            await fs.promises.lstat(socketPath);
            throw new Error(`Refusing to replace existing path: ${socketPath}`);
        } catch (error) {
            if (error.code !== 'ENOENT') throw error;
        }
        const server = net.createServer(socket => this.accept(socket));
        this.server = server;
        this.stopping = false;
        try {
            await new Promise((resolve, reject) => {
                const fail = error => { server.removeListener('listening', ready); reject(error); };
                const ready = () => { server.removeListener('error', fail); resolve(); };
                server.once('error', fail);
                server.once('listening', ready);
                server.listen({ path: socketPath, readableAll: false, writableAll: false });
            });
            this.identity = await fs.promises.lstat(socketPath);
            await fs.promises.chmod(socketPath, 0o600);
            this.socketPath = socketPath;
            server.on('error', error => this.report(`Listener: ${error.message}`));
            this.report(`Listening: ${socketPath}`);
            return socketPath;
        } catch (error) {
            this.server = undefined;
            server.close();
            await this.unlinkOwned(socketPath);
            throw error;
        }
    }

    accept(socket) {
        // Do not accept traffic during the interval before chmod completes.
        if (!this.socketPath || this.stopping || this.rawSockets.size >= MAX_CONNECTIONS) {
            socket.destroy();
            return;
        }
        this.rawSockets.add(socket);
        let buffer = Buffer.alloc(0);
        let connection;
        let timer = setTimeout(() => socket.destroy(new Error('WS debug handshake timed out')), HANDSHAKE_TIMEOUT_MS);
        timer.unref();
        const clearTimer = () => { clearTimeout(timer); timer = undefined; };
        socket.on('error', error => this.report(`Connection: ${error.message}`));
        socket.on('close', () => {
            clearTimer();
            this.rawSockets.delete(socket);
            if (connection) connection.end();
        });
        socket.on('data', bytes => {
            try {
                if (connection) { connection.receive(bytes); return; }
                const newline = bytes.indexOf(10);
                const prefixLength = newline < 0 ? bytes.length : newline + 1;
                if (buffer.length + prefixLength > MAX_HEADER) throw new Error('WS debug handshake exceeds 8 KiB');
                buffer = Buffer.concat([buffer, bytes.subarray(0, prefixLength)]);
                if (newline < 0) return;
                if (!buffer.subarray(0, 7).equals(Buffer.from('WSDBG1 '))) throw new Error('Unsupported WS debug handshake');
                const identity = decodeJson(buffer.subarray(7, buffer.length - 1));
                if (!identity || identity.protocol !== 1 || !Number.isSafeInteger(identity.pid) || identity.pid < 1 ||
                    typeof identity.configuration !== 'string' || Buffer.byteLength(identity.configuration) > 4096 ||
                    identity.configuration.includes('\0')) throw new Error('Invalid WS debug identity');
                clearTimer();
                connection = new DebugConnection(socket, identity, this.report, conn => {
                    this.pending.delete(conn.token);
                    this.connections.delete(conn);
                });
                this.connections.add(connection);
                this.pending.set(connection.token, connection);
                timer = setTimeout(() => {
                    if (!connection.claimed) connection.dispose();
                }, HANDSHAKE_TIMEOUT_MS);
                timer.unref();
                // Keep bytes following the handshake: TCP-like stream chunking
                // does not preserve the boundary between the two protocols.
                if (bytes.length > prefixLength) connection.receive(bytes.subarray(prefixLength));
                Promise.resolve(this.onConnection(connection)).then(started => {
                    if (!started) connection.dispose();
                }).catch(error => {
                    this.report(`Could not start ws ${identity.pid}: ${error.message}`);
                    connection.dispose();
                });
            } catch (error) {
                this.report(error.message);
                socket.destroy();
            }
        });
    }

    claim(token) {
        const connection = this.pending.get(token);
        if (!connection || connection.ended || connection.claimed) throw new Error('WS debug connection is no longer available');
        connection.claimed = true;
        this.pending.delete(token);
        return connection;
    }

    async unlinkOwned(socketPath) {
        if (!socketPath || !this.identity) return;
        try {
            const current = await fs.promises.lstat(socketPath);
            if (current.isSocket() && current.dev === this.identity.dev && current.ino === this.identity.ino) {
                await fs.promises.unlink(socketPath);
            }
        } catch (error) {
            if (error.code !== 'ENOENT') this.report(`Socket cleanup: ${error.message}`);
        }
    }

    async stop() {
        if (this.starting) {
            try { await this.starting; } catch (_) { return; }
        }
        if (!this.server) return;
        this.stopping = true;
        const server = this.server;
        this.server = undefined;
        for (const socket of this.rawSockets) socket.destroy();
        await new Promise(resolve => server.close(resolve));
        await this.unlinkOwned(this.socketPath);
        this.socketPath = undefined;
        this.identity = undefined;
        this.report('Listener stopped; ws debug connections detached.');
    }
}

module.exports = { DebugListener, DebugConnection, DapParser, defaultSocketPath, frame, MAX_BODY, MAX_HEADER };

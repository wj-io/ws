'use strict';

const { DebugListener, defaultSocketPath } = require('./listener');
const HUB = Symbol.for('ws.debug.listener.v1');

// Both the combined WS extension and the optional Lua compatibility extension
// run in the same extension host. A host owns one listener, independent of how
// many adapters/extensions use it. Connection routing is fixed when accepted.
function acquireDebugHub(owner) {
    let hub = globalThis[HUB];
    if (!hub) {
        hub = { owners: new Map() };
        hub.listener = new DebugListener({
            report: message => { for (const item of hub.owners.values()) item.report?.(message); },
            onConnection: connection => {
                const selected = [...hub.owners.values()].sort((a, b) => b.priority - a.priority)[0];
                return selected ? selected.onConnection(connection) : false;
            },
        });
        globalThis[HUB] = hub;
    }
    if (hub.owners.has(owner.id)) throw new Error('WS debug extension is already active');
    hub.owners.set(owner.id, owner);
    let released = false;
    return {
        listener: hub.listener,
        async start(configured = '') {
            const requested = configured || hub.listener.socketPath || defaultSocketPath();
            if (hub.listener.socketPath && hub.listener.socketPath !== requested) {
                throw new Error(`WS debug listener is already using ${hub.listener.socketPath}; stop it before changing the socket path`);
            }
            return hub.listener.start(requested);
        },
        stop: () => hub.listener.stop(),
        claim: token => hub.listener.claim(token),
        async dispose() {
            if (released) return;
            released = true;
            hub.owners.delete(owner.id);
            if (!hub.owners.size) {
                await hub.listener.stop();
                if (!hub.owners.size && globalThis[HUB] === hub) delete globalThis[HUB];
            }
        },
    };
}

module.exports = { acquireDebugHub };

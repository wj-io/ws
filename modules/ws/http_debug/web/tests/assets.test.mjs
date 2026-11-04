import test from 'node:test';
import assert from 'node:assert/strict';
import {readFile, readdir} from 'node:fs/promises';
import {createHash} from 'node:crypto';

const root = new URL('../', import.meta.url);
const sha = data => createHash('sha256').update(data).digest('hex');

test('committed assets match all current source inputs and output fingerprints', async () => {
  const manifest = JSON.parse(await readFile(new URL('dist/manifest.json', root), 'utf8'));
  assert.equal(manifest.schema, 'ws-http-debug-assets-v1');
  const expected = new Set(['build.mjs', 'package.json', 'package-lock.json']);
  async function walk(directory) {
    for (const entry of await readdir(new URL(directory + '/', root), {withFileTypes: true})) {
      const name = `${directory}/${entry.name}`;
      if (entry.isDirectory()) await walk(name);
      else if (entry.isFile()) expected.add(name);
    }
  }
  await walk('src');
  assert.deepEqual(new Set(Object.keys(manifest.inputs)), expected);
  for (const [name, hash] of Object.entries(manifest.inputs)) assert.equal(sha(await readFile(new URL(name, root))), hash, name);
  assert.deepEqual(Object.keys(manifest.outputs).sort(), ['app.css', 'app.js', 'index.html', 'licenses.txt']);
  for (const [name, hash] of Object.entries(manifest.outputs)) {
    const contents = await readFile(new URL(`dist/${name}`, root));
    assert.equal(sha(contents), hash, name);
    assert.ok(contents.length < 1048576, `${name} must fit the response budget`);
  }
});

test('offline entry references only local static assets and records third-party licenses', async () => {
  const html = await readFile(new URL('dist/index.html', root), 'utf8');
  assert.ok(html.includes('src="/app.js"'));
  assert.ok(html.includes('href="/app.css"'));
  assert.ok(!/https?:\/\//.test(html));
  const licenses = await readFile(new URL('dist/licenses.txt', root), 'utf8');
  assert.ok(licenses.includes('react 19.2.7'));
  assert.ok(licenses.includes('react-dom 19.2.7'));
  assert.ok(licenses.includes('Permission is hereby granted'));
});

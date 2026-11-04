import {build} from 'esbuild';
import {readFile, writeFile, mkdir, readdir} from 'node:fs/promises';
import {createHash} from 'node:crypto';
import {fileURLToPath} from 'node:url';
import path from 'node:path';

const root = path.dirname(fileURLToPath(import.meta.url));
const sha = data => createHash('sha256').update(data).digest('hex');
await mkdir(path.join(root, 'dist'), {recursive: true});
await build({
  absWorkingDir: root, entryPoints: ['src/app.jsx'], outfile: 'dist/app.js',
  bundle: true, minify: true, sourcemap: false, target: ['es2022'],
  define: {'process.env.NODE_ENV': '"production"'}, legalComments: 'none'
});
await writeFile(path.join(root, 'dist/index.html'), await readFile(path.join(root, 'src/index.html')));
const licenses = [];
for (const name of ['react', 'react-dom', 'scheduler']) {
  const packageInfo = JSON.parse(await readFile(path.join(root, 'node_modules', name, 'package.json'), 'utf8'));
  licenses.push(`${name} ${packageInfo.version}\n${await readFile(path.join(root, 'node_modules', name, 'LICENSE'), 'utf8')}`);
}
await writeFile(path.join(root, 'dist/licenses.txt'), licenses.join('\n\n'));
const inputs = {};
async function addFiles(directory) {
  for (const entry of (await readdir(path.join(root, directory), {withFileTypes: true})).sort((a, b) => a.name.localeCompare(b.name))) {
    const relative = `${directory}/${entry.name}`;
    if (entry.isDirectory()) await addFiles(relative);
    else if (entry.isFile()) inputs[relative] = sha(await readFile(path.join(root, relative)));
  }
}
for (const file of ['package.json', 'package-lock.json', 'build.mjs']) inputs[file] = sha(await readFile(path.join(root, file)));
await addFiles('src');
const outputs = {};
for (const file of ['index.html', 'app.js', 'app.css', 'licenses.txt']) {
  const contents = await readFile(path.join(root, 'dist', file));
  if (contents.length > 1024 * 1024) throw new Error(`asset exceeds 1 MiB: ${file}`);
  outputs[file] = sha(contents);
}
await writeFile(path.join(root, 'dist/manifest.json'), JSON.stringify({schema: 'ws-http-debug-assets-v1', inputs, outputs}, null, 2) + '\n');
console.log('Built offline WS HTTP debug assets.');

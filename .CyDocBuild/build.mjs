import { readFileSync, writeFileSync, readdirSync, existsSync, copyFileSync, mkdirSync } from 'node:fs';
import { resolve, dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { spawnSync } from 'node:child_process';

const workspace = dirname(fileURLToPath(import.meta.url));
const [command = 'build', ...args] = process.argv.slice(2);
if (!['build', 'check'].includes(command) || args.length > 1) {
  throw new Error('Usage: node .CyDocBuild/build.mjs [build|check] [path-to-built-CyDoc]');
}
if (Number(process.versions.node.split('.')[0]) < 22) {
  throw new Error('Documentation generation requires Node.js 22 or later.');
}
const root = resolve(args[0] || process.env.CYDOC_ROOT || join(workspace, 'node_modules/cydoc'));
const toolchain = JSON.parse(readFileSync(join(workspace, 'package.json'), 'utf8'));
const cydoc = JSON.parse(readFileSync(join(root, 'package.json'), 'utf8'));
if (cydoc.name !== 'cydoc' || cydoc.version !== toolchain.config.cydocVersion) {
  throw new Error(`Expected official CyDoc ${toolchain.config.cydocVersion}; found ${cydoc.name} ${cydoc.version}.`);
}
if (!existsSync(join(root, 'dist/index.js'))) {
  throw new Error('Build the official CyDoc checkout before generating this manual.');
}
const result = spawnSync(process.execPath, [join(root, 'tools/cli.mjs'), command,
  join(workspace, 'cydoc.config.json')], { cwd: workspace, stdio: 'inherit' });
if (result.error) throw result.error;
if (result.status !== 0) process.exit(result.status ?? 1);
const notices = join(workspace, '../Documentation/DocData/licenses');
mkdirSync(notices, { recursive: true });
copyFileSync(join(root, 'LICENSE'), join(notices, 'CyDoc-MIT.txt'));
copyFileSync(join(workspace, '../LICENSE'), join(notices, 'CyPylor-MIT.txt'));
copyFileSync(join(workspace, '../third_party/licenses/SDL3-zlib.txt'), join(notices, 'SDL3-zlib.txt'));
copyFileSync(join(workspace, '../third_party/licenses/CyInsightLib-MIT.txt'), join(notices, 'CyInsightLib-MIT.txt'));
for (const [name, file, output] of [
  ['marked', 'LICENSE.md', 'marked-MIT.txt'],
  ['prismjs', 'LICENSE', 'PrismJS-MIT.txt'],
  ['esbuild', 'LICENSE.md', 'esbuild-MIT.txt']
]) {
  // Resolve each producer from the selected checkout/package, not this project.
  const { createRequire } = await import('node:module');
  const require = createRequire(join(root, 'package.json'));
  let directory = dirname(require.resolve(name));
  while (!existsSync(join(directory, 'package.json'))) {
    const parent = dirname(directory);
    if (parent === directory) throw new Error(`Cannot locate ${name} license.`);
    directory = parent;
  }
  copyFileSync(join(directory, file), join(notices, output));
}
// Preserve complete license text while normalizing copied whitespace for Git.
for (const name of readdirSync(notices)) {
  const path = join(notices, name);
  const normalized = readFileSync(path, 'utf8').split(/\r?\n/)
    .map(line => line.trimEnd()).join('\n').trimEnd() + '\n';
  writeFileSync(path, normalized);
}

/* What the firmwares embed of the web, built from its sources (npm run embed) and committed: the page
   (components/zilloscope_web/page.html) and the modules of its tabs (modules.ts). Building a firmware needs no Node.js:
   zilloscope_web puts in the page the modules of the tabs the display has, and compresses them together.
   npm run embed -- <folder>...: the modules of these components only, wherever they are. */
import { resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

import { build } from 'vite';

import { moduleConfig, modulesOf, repositoryModules } from './modules';

// From the folder npm was called from: it runs the script in web/
const folders = process.argv.slice(2).map((folder) => resolve(process.env.INIT_CWD ?? '.', folder));
for (const folder of folders)
  if (modulesOf(folder).length === 0) throw new Error(`${folder}: no view to build (web/<name>-view.ts)`);

if (folders.length === 0) await build({ configFile: fileURLToPath(new URL('vite.config.ts', import.meta.url)) });
for (const module of folders.length ? folders.flatMap(modulesOf) : repositoryModules()) {
  await build(moduleConfig(module));
  console.log(module);
}

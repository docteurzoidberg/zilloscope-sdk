/* What the firmwares embed of the web, built from its sources (npm run embed) and committed: the page
   (components/zilloscope_web/page.html) and the modules of its tabs (modules.ts). Building a firmware needs no Node.js. */
import { basename, dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

import { build } from 'vite';

import { MODULES, moduleConfig } from './modules';

const ROOT = fileURLToPath(new URL('../../', import.meta.url));

await build({ configFile: join(ROOT, 'web/embed/vite.config.ts') });
for (const [file, source] of Object.entries(MODULES)) await build(moduleConfig(source, basename(file), join(ROOT, dirname(file))));

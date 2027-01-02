/* The views of the page's tabs that are modules of their own, each in the folder of the component that declares the tab
   (registry.Tab, module), and how one is built: without what it shares with the page (src/page.ts). */
import { readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';

import type { InlineConfig, Plugin } from 'vite';

import { minifyTemplates } from './minify';

const here = (path: string) => fileURLToPath(new URL(path, import.meta.url));
const PAGE = here('src/page.ts');

/* By the built file, from the repository: its source, from web/embed */
export const MODULES: Record<string, string> = {
  'components/zilloscope_paint/paint.js': 'src/elements/paint/paint-view.ts',
  'components/zilloscope_sd/files.js': 'src/files/files-view.ts',
};

/* The number of the page's interface, which a built module says first (zilloscope_web, tab_modules) */
export function pageInterface(): number {
  return Number(/<meta name="zilloscope-page" content="(\d+)">/.exec(readFileSync(here('page.html'), 'utf8'))![1]);
}

/* src/page.ts as a module finds it: what the page put in globalThis.zilloscopePage */
function fromPage(): Plugin {
  return {
    name: 'zilloscope-from-page',
    enforce: 'pre',
    resolveId(source) {
      if (/^lit($|[-/])/.test(source)) this.error(`a module takes Lit from the page: import it from ${PAGE}`);
    },
    load(id) {
      if (id !== PAGE) return null;
      const names = [...readFileSync(PAGE, 'utf8').matchAll(/^export \{ ([^}]+) \}/gm)].flatMap((found) => found[1].split(', '));
      return `const page = globalThis.zilloscopePage;\n${names.map((name) => `export const ${name} = page.${name};`).join('\n')}\n`;
    },
    writeBundle(options, bundle) {
      for (const name of Object.keys(bundle)) {
        const file = join(options.dir!, name);
        writeFileSync(file, `/*zilloscope-page ${pageInterface()}*/${readFileSync(file, 'utf8')}`);
      }
    },
  };
}

/* The build of one of them into a folder */
export function moduleConfig(source: string, name: string, outDir: string): InlineConfig {
  return {
    configFile: false,
    root: here('.'),
    logLevel: 'warn',
    plugins: [fromPage(), minifyTemplates()],
    build: {
      outDir,
      emptyOutDir: false,
      target: 'es2022',
      modulePreload: false,
      reportCompressedSize: false,
      rollupOptions: { input: join(here('.'), source), output: { entryFileNames: name } },
    },
  };
}

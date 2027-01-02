/* The views of the page's tabs that are modules of their own, each in the folder of the component that declares the tab
   (registry.Tab, module) with its sources beside it, in web/; and how one is built: without what it shares with the page
   (src/page.ts). A component of another repository is built the same way: npm run embed -- <its folder>. */
import { existsSync, readFileSync, readdirSync, writeFileSync } from 'node:fs';
import { basename, dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

import type { InlineConfig, Plugin } from 'vite';

import { minifyTemplates } from './minify';

const here = (path: string) => fileURLToPath(new URL(path, import.meta.url));
const PAGE = here('src/page.ts');

const ROOT = here('../..');

/* How a view names what it takes from here, whatever the folder of its component (web/tsconfig.json has the same) */
export const aliases = [
  { find: /^zilloscope\/page$/, replacement: PAGE },
  { find: /^zilloscope\/common\//, replacement: here('../common/') },
];

/* The source of a built module: <component>/<name>.js comes from <component>/web/<name>-view.ts */
export function sourceOf(built: string): string {
  return join(dirname(built), 'web', `${basename(built, '.js')}-view.ts`);
}

/* The modules a component's folder has sources for, built or not */
export function modulesOf(component: string): string[] {
  const web = join(component, 'web');
  if (!existsSync(web)) return [];
  return readdirSync(web).flatMap((file) => file.endsWith('-view.ts') ? [join(component, file.replace('-view.ts', '.js'))] : []);
}

/* Those of every component of the repository: the core's, the test display's and the projects' */
export function repositoryModules(): string[] {
  const projects = readdirSync(join(ROOT, 'projects')).map((name) => join('projects', name, 'esphome/components'));
  return ['components', 'tests/esphome/components', ...projects].map((folder) => join(ROOT, folder)).filter(existsSync)
    .flatMap((folder) => [...new Set(readdirSync(folder, { recursive: true, withFileTypes: true })
      .filter((entry) => entry.isDirectory() && entry.name === 'web').map((entry) => entry.parentPath))])
    .flatMap(modulesOf).sort();
}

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
      if (/^lit($|[-/])/.test(source)) this.error("a module takes Lit from the page: import it from 'zilloscope/page'");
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

/* The build of one of them, into its component's folder or another */
export function moduleConfig(built: string, outDir = dirname(built)): InlineConfig {
  return {
    configFile: false,
    root: here('.'),
    logLevel: 'warn',
    plugins: [fromPage(), minifyTemplates()],
    resolve: { alias: aliases },
    build: {
      outDir,
      emptyOutDir: false,
      target: 'es2022',
      modulePreload: false,
      reportCompressedSize: false,
      rollupOptions: { input: sourceOf(built), output: { entryFileNames: basename(built) } },
    },
  };
}

/* Builds the display's web page into one minified file, components/zilloscope_web/page.html (npm run embed), the
   stack of ESPHome's own web_server page: Lit, the HTML and CSS of its templates minified (minify-literals), the
   scripts and styles inlined (vite-plugin-singlefile), the page minified (html-minifier-next). The file is committed:
   building a firmware does not need Node.js; __init__.py gzips it into the firmware. A test checks it is the build of
   the sources (embed.test.ts). In development the simulator serves the sources through Vite (web/simulator/server). */
import { readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';

import { minify } from 'html-minifier-next';
import { minifyHTMLLiterals } from 'minify-literals';
import { defineConfig, type Plugin } from 'vite';
import { viteSingleFile } from 'vite-plugin-singlefile';

const here = (path: string) => fileURLToPath(new URL(path, import.meta.url));

/* The HTML and CSS inside the html`` and css`` templates, before TypeScript is stripped */
function minifyTemplates(): Plugin {
  return {
    name: 'zilloscope-minify-templates',
    apply: 'build',
    enforce: 'pre',
    async transform(code, id) {
      if (!/\.ts$/.test(id) || !/\b(html|css|svg)`/.test(code)) return null;
      const result = await minifyHTMLLiterals(code, { fileName: id });
      return result ? { code: result.code, map: result.map } : null;
    },
  };
}

/* The page itself, once written with everything inlined (after vite-plugin-singlefile, which looks for the tags as
   Vite writes them) */
function minifyPage(): Plugin {
  return {
    name: 'zilloscope-minify-page',
    apply: 'build',
    async writeBundle(options, bundle) {
      for (const name of Object.keys(bundle)) {
        if (!name.endsWith('.html')) continue;
        const file = join(options.dir!, name);
        writeFileSync(file, await minify(readFileSync(file, 'utf8'), {
          collapseWhitespace: true,
          removeComments: true,
          minifyCSS: true,
          removeAttributeQuotes: true,
          removeRedundantAttributes: true,
          useShortDoctype: true,
        }));
      }
    },
  };
}

export default defineConfig({
  root: here('.'),
  base: './',
  logLevel: 'warn',
  plugins: [minifyTemplates(), viteSingleFile({ removeViteModuleLoader: true }), minifyPage()],
  server: { fs: { allow: [here('..')] } },
  build: {
    outDir: here('../../components/zilloscope_web'),
    emptyOutDir: false,
    target: 'es2022',
    modulePreload: false,
    reportCompressedSize: false,
    rollupOptions: { input: here('page.html') },
  },
});

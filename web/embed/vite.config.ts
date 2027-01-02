/* Builds the display's web page into one minified file, components/zilloscope_web/page.html (npm run embed), the
   stack of ESPHome's own web_server page (the views of some tabs apart: modules.ts): Lit, the HTML and CSS of its templates minified (minify-literals), the
   scripts and styles inlined (vite-plugin-singlefile), the page minified (html-minifier-next). The file is committed:
   building a firmware does not need Node.js; __init__.py gzips it into the firmware. A test checks it is the build of
   the sources (embed.test.ts). In development the simulator serves the sources through Vite (web/simulator/server);
   against a real display, `ZS_DEVICE=<address> npx vite --config embed/vite.config.ts` serves them and passes the
   display's routes to it (its info, the HTTP fallback, ESPHome's interface, events and REST API), the WebSocket going
   straight to the display (__ZS_DEVICE__ in channel.ts). */
import { readFileSync, writeFileSync } from 'node:fs';
import { basename, dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

import { minify } from 'html-minifier-next';
import { defineConfig, type Plugin } from 'vite';
import { viteSingleFile } from 'vite-plugin-singlefile';

import { DENIED_FILES } from '../simulator/server/access';
import { minifyTemplates } from './minify';
import { aliases, repositoryModules, sourceOf } from './modules';

const here = (path: string) => fileURLToPath(new URL(path, import.meta.url));
const device = process.env.ZS_DEVICE ?? '';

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

/* In development, the page at / as on the display: ESPHome's script takes its routes from the page's path */
function pageAtRoot(): Plugin {
  return {
    name: 'zilloscope-page-at-root',
    apply: 'serve',
    configureServer(server) {
      server.middlewares.use((request, _response, next) => {
        if (request.url === '/' || request.url?.startsWith('/?')) request.url = `/page.html${request.url.slice(1)}`;
        next();
      });
    },
  };
}

/* In development against a display, the views of its tabs from their sources too: in the page it serves, they have no
   address */
function tabsFromSources(): Plugin {
  return {
    name: 'zilloscope-tabs-from-sources',
    apply: 'serve',
    configureServer(server) {
      server.middlewares.use((request, response, next) => {
        const tab = /^\/zilloscope\/tabs\/(\w+)\.js$/.exec(request.url ?? '')?.[1];
        const built = tab && repositoryModules().find((file) => basename(file) === `${tab}.js`);
        if (!built) return next();
        response.setHeader('content-type', 'text/javascript');
        response.end(`import '/@fs${sourceOf(built)}';`);
      });
    },
  };
}

export default defineConfig({
  root: here('.'),
  base: './',
  logLevel: 'warn',
  plugins: [pageAtRoot(), tabsFromSources(), minifyTemplates(), viteSingleFile({ removeViteModuleLoader: true }), minifyPage()],
  resolve: { alias: aliases },  // the modules, served from their sources by the simulator
  define: { __ZS_DEVICE__: JSON.stringify(device) },
  server: {
    // web/ but the simulators' state and local notes: the simulator serves the page from its sources to the network
    fs: { allow: [here('..'), ...repositoryModules().map((file) => dirname(sourceOf(file)))], deny: DENIED_FILES },
    // Everything but the page's sources: the display's. Without the page's origin: the display refuses (403) a
    // request from another one, as a module script or a POST sends.
    proxy: device ? {
      '^/(zilloscope|events|update|light|switch|select|text|button|sensor|text_sensor|binary_sensor|number|fan|lock|cover|valve|date|time|datetime|climate|water_heater|event)(/|$)': {
        target: `http://${device}`,
        configure: (proxy) => proxy.on('proxyReq', (request) => request.removeHeader('origin')),
      },
    } : undefined,
  },
  build: {
    outDir: here('../../components/zilloscope_web'),
    emptyOutDir: false,
    target: 'es2022',
    modulePreload: false,
    reportCompressedSize: false,
    rollupOptions: { input: here('page.html') },
  },
});

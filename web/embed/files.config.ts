/* Builds the Files tab into a module of its own, components/zilloscope_web/files.js (npm run embed): embedded only in the
   firmware of a display that has the tab, served at /zilloscope/files.js, loaded by the page when the tab is opened. */
import { fileURLToPath } from 'node:url';

import { defineConfig } from 'vite';

import { minifyTemplates } from './minify';

const here = (path: string) => fileURLToPath(new URL(path, import.meta.url));

export default defineConfig({
  root: here('.'),
  logLevel: 'warn',
  plugins: [minifyTemplates()],
  build: {
    outDir: here('../../components/zilloscope_web'),
    emptyOutDir: false,
    target: 'es2022',
    modulePreload: false,
    reportCompressedSize: false,
    rollupOptions: { input: here('src/files/files-view.ts'), output: { entryFileNames: 'files.js' } },
  },
});

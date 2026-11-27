// Builds the Home Assistant card as one ES module: ../build/card/zilloscope-card.js. The mirror modules of the
// projects stay apart (build/wasm/<project>_web.mjs, copied by tools/build-card.sh): the card loads them on demand.
import { defineConfig } from 'vite';

export default defineConfig({
  build: {
    outDir: '../build/card',
    emptyOutDir: false,
    target: 'es2022',
    lib: { entry: 'card/zilloscope-card.ts', formats: ['es'], fileName: () => 'zilloscope-card.js' },
  },
});

/* What the firmware embeds, the page and the modules of its tabs (modules.ts), is the build of its sources: after a change
   in web/embed (or in the code it shares, web/common), `npm run embed` and commit what it writes too. */
import assert from 'node:assert/strict';
import { mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { basename, join } from 'node:path';
import { test } from 'node:test';
import { fileURLToPath } from 'node:url';

import { build } from 'vite';

import { MODULES, moduleConfig, pageInterface } from './modules';

const ROOT = fileURLToPath(new URL('../../', import.meta.url));
const PAGE = 'components/zilloscope_web/page.html';
const read = (file: string) => readFileSync(join(ROOT, file), 'utf8');

for (const file of [PAGE, ...Object.keys(MODULES)]) test(`${file} is the build of its sources`, async () => {
  const out = mkdtempSync(join(tmpdir(), 'zilloscope-embed-'));
  try {
    await build(MODULES[file] ? moduleConfig(MODULES[file], basename(file), out)
      : { configFile: join(ROOT, 'web/embed/vite.config.ts'), logLevel: 'silent', build: { outDir: out } });
    assert.ok(readFileSync(join(out, basename(file)), 'utf8') === read(file), `${file} is not the build of its sources: run \`npm run embed\` in web/`);
  } finally {
    rmSync(out, { recursive: true, force: true });
  }
});

/* A module takes Lit, the look and the icons from the page, and says which interface of the page it is built for */
for (const file of Object.keys(MODULES)) test(`${file} leaves to the page what they share`, () => {
  const module = read(file);
  assert.ok(module.startsWith(`/*zilloscope-page ${pageInterface()}*/`));
  assert.ok(module.includes('zilloscopePage') && !module.includes('litElementVersions') && !module.includes('litHtmlVersions'));
});

/* The SVG elements of the icons keep their "/>": without it the browser nests each in the one before, and only the
   first one is drawn (minify.ts, keepClosingSlash) */
test('the SVG elements of the page stay closed', () => {
  const page = read(PAGE);
  const open = page.match(/<(path|circle|rect|ellipse|line|polyline|polygon)\b[^>]*[^/]>/g) ?? [];
  assert.deepEqual(open.slice(0, 3), [], 'SVG elements without "/>" in page.html');
  assert.ok(page.includes('<path d="M13.5 7l3 3"/>'), 'the pencil icon whole');
});

/* A display pays only for the tabs it has: the view of a module's is in the module only */
for (const [file, texts] of [['components/zilloscope_sd/files.js', ['Memory card', 'New folder']],
  ['components/zilloscope_paint/paint.js', ['zs-paint-toolbox', 'Images in this browser']]] as const) test(`${file} is not in the page`, () => {
  for (const text of texts) {
    assert.ok(read(file).includes(text), `"${text}" in ${file}`);
    assert.ok(!read(PAGE).includes(text), `"${text}" in the page`);
  }
});

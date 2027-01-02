/* What the firmware embeds, the page and the module of its Files tab (components/zilloscope_web/page.html, files.js), is
   the build of its sources: after a change in web/embed (or in the code it shares, web/common), `npm run embed` and
   commit both with it. */
import assert from 'node:assert/strict';
import { mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { test } from 'node:test';
import { fileURLToPath } from 'node:url';

import { build } from 'vite';

const here = fileURLToPath(new URL('.', import.meta.url));

for (const [file, config] of [['page.html', 'vite.config.ts'], ['files.js', 'files.config.ts']]) test(`components/zilloscope_web/${file} is the build of web/embed`, async () => {
  const out = mkdtempSync(join(tmpdir(), 'zilloscope-embed-'));
  try {
    await build({ configFile: join(here, config), logLevel: 'silent', build: { outDir: out } });
    const built = readFileSync(join(out, file), 'utf8');
    const committed = readFileSync(join(here, '../../components/zilloscope_web', file), 'utf8');
    assert.ok(built === committed, `${file} is not the build of web/embed: run \`npm run embed\` in web/`);
  } finally {
    rmSync(out, { recursive: true, force: true });
  }
});

/* The SVG elements of the icons keep their "/>": without it the browser nests each in the one before, and only the
   first one is drawn (vite.config.ts, keepClosingSlash) */
test('the SVG elements of the page stay closed', () => {
  const page = readFileSync(join(here, '../../components/zilloscope_web/page.html'), 'utf8');
  const open = page.match(/<(path|circle|rect|ellipse|line|polyline|polygon)\b[^>]*[^/]>/g) ?? [];
  assert.deepEqual(open.slice(0, 3), [], 'SVG elements without "/>" in page.html');
  assert.ok(page.includes('<path d="M13.5 7l3 3"/>'), 'the pencil icon whole');
});

/* A display without a card reader pays nothing for the Files tab: its view is in the module only */
test('the Files tab is not in the page', () => {
  const read = (file: string) => readFileSync(join(here, '../../components/zilloscope_web', file), 'utf8');
  for (const text of ['Memory card', 'New folder']) {
    assert.ok(read('files.js').includes(text), `"${text}" in files.js`);
    assert.ok(!read('page.html').includes(text), `"${text}" in page.html`);
  }
});

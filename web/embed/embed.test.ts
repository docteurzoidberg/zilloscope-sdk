/* The page the firmware embeds, components/zilloscope_web/page.html, is the build of its sources: after a change in
   web/embed (or in the code it shares, web/common), `npm run embed` and commit the page with it. */
import assert from 'node:assert/strict';
import { mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { test } from 'node:test';
import { fileURLToPath } from 'node:url';

import { build } from 'vite';

const here = fileURLToPath(new URL('.', import.meta.url));

test('components/zilloscope_web/page.html is the build of web/embed', async () => {
  const out = mkdtempSync(join(tmpdir(), 'zilloscope-embed-'));
  try {
    await build({ configFile: join(here, 'vite.config.ts'), logLevel: 'silent', build: { outDir: out } });
    const built = readFileSync(join(out, 'page.html'), 'utf8');
    const committed = readFileSync(join(here, '../../components/zilloscope_web/page.html'), 'utf8');
    assert.ok(built === committed, 'page.html is not the build of web/embed: run `npm run embed` in web/');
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

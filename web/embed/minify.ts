/* The HTML and CSS inside the html`` and css`` templates, minified before TypeScript is stripped: for the page
   (vite.config.ts) and its modules (files.config.ts). */
import { minifyHTMLLiterals } from 'minify-literals';
import type { Plugin } from 'vite';

export function minifyTemplates(): Plugin {
  return {
    name: 'zilloscope-minify-templates',
    apply: 'build',
    enforce: 'pre',
    async transform(code, id) {
      if (!/\.ts$/.test(id) || !/\b(html|css|svg)`/.test(code)) return null;
      // keepClosingSlash: an svg`` template holds bare SVG elements (no <svg> around them for the minifier to see):
      // without their "/>", the browser nests each <path> in the one before, and only the first is drawn
      const result = await minifyHTMLLiterals(code, { fileName: id, html: { keepClosingSlash: true } });
      return result ? { code: result.code, map: result.map } : null;
    },
  };
}

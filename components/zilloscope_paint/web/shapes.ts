/* The geometry of the tools: the points a shape's outline goes through (drawn as a stroke of the brush), the rows of a
   filled shape, the area of a flood fill. */
import type { Canvas, Point } from 'zilloscope/common/paint';
import type { Run } from './encode';

const box = (a: Point, b: Point) =>
  [Math.min(a[0], b[0]), Math.min(a[1], b[1]), Math.max(a[0], b[0]), Math.max(a[1], b[1])] as const;

/* A rectangle's outline from one corner to the other, closed */
export function rectPoints(a: Point, b: Point): Point[] {
  const [x0, y0, x1, y1] = box(a, b);
  return [[x0, y0], [x1, y0], [x1, y1], [x0, y1], [x0, y0]];
}

export function rectRuns(a: Point, b: Point): Run[] {
  const [x0, y0, x1, y1] = box(a, b);
  const runs: Run[] = [];
  for (let y = y0; y <= y1; y++) runs.push([y, x0, x1]);
  return runs;
}

/* An ellipse in the box from a to b: its outline, point after point around it (neighbours one pixel apart), closed */
export function ellipsePoints(a: Point, b: Point): Point[] {
  const [x0, y0, x1, y1] = box(a, b);
  const cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, rx = (x1 - x0) / 2, ry = (y1 - y0) / 2;
  if (rx === 0 || ry === 0) return [[x0, y0], [x1, y1]];
  const steps = Math.max(8, Math.ceil(4 * (rx + ry)));
  const points: Point[] = [];
  for (let k = 0; k <= steps; k++) {
    const t = (2 * Math.PI * k) / steps;
    const p: Point = [Math.round(cx + rx * Math.cos(t)), Math.round(cy + ry * Math.sin(t))];
    const last = points[points.length - 1];
    if (!last || last[0] !== p[0] || last[1] !== p[1]) points.push(p);
  }
  return points;
}

/* A filled ellipse in the box from a to b, row by row (the pixels whose centre is inside) */
export function ellipseRuns(a: Point, b: Point): Run[] {
  const [x0, y0, x1, y1] = box(a, b);
  const cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, rx = (x1 - x0) / 2 + 0.5, ry = (y1 - y0) / 2 + 0.5;
  const runs: Run[] = [];
  for (let y = y0; y <= y1; y++) {
    const dy = (y - cy) / ry;
    if (dy * dy > 1) continue;
    const half = rx * Math.sqrt(1 - dy * dy);
    const from = Math.max(x0, Math.ceil(cx - half - 1e-9)), to = Math.min(x1, Math.floor(cx + half + 1e-9));
    if (from <= to) runs.push([y, from, to]);
  }
  return runs;
}

/* The area of one colour around (x, y), four neighbours, row by row; nothing if it already has the colour */
export function floodRuns(canvas: Canvas, x: number, y: number): Run[] {
  const { width, height, data } = canvas;
  if (x < 0 || y < 0 || x >= width || y >= height) return [];
  const at = (y * width + x) * 3;
  const [r, g, b] = [data[at], data[at + 1], data[at + 2]];
  const same = (px: number, py: number) => {
    const i = (py * width + px) * 3;
    return data[i] === r && data[i + 1] === g && data[i + 2] === b;
  };
  const seen = new Uint8Array(width * height);
  const runs: Run[] = [];
  const stack: Point[] = [[x, y]];
  while (stack.length) {
    const [sx, sy] = stack.pop()!;
    if (seen[sy * width + sx] || !same(sx, sy)) continue;
    let x0 = sx, x1 = sx;
    while (x0 > 0 && !seen[sy * width + x0 - 1] && same(x0 - 1, sy)) x0--;
    while (x1 < width - 1 && !seen[sy * width + x1 + 1] && same(x1 + 1, sy)) x1++;
    for (let px = x0; px <= x1; px++) seen[sy * width + px] = 1;
    runs.push([sy, x0, x1]);
    for (const ny of [sy - 1, sy + 1]) {
      if (ny < 0 || ny >= height) continue;
      for (let px = x0; px <= x1; px++) if (!seen[ny * width + px] && same(px, ny)) stack.push([px, ny]);
    }
  }
  return runs.sort((p, q) => p[0] - q[0] || p[1] - q[1]);
}

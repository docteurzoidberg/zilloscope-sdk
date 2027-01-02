/* What the paint feature offers: its tools, the brush sizes, its palette. */
import type { Rgb } from 'zilloscope/common/paint';
import { MAX_BRUSH } from 'zilloscope/common/paint';

export type ToolId = 'pencil' | 'eraser' | 'fill' | 'picker' | 'line' | 'rect' | 'ellipse';

export interface Tool {
  id: ToolId;
  name: string;
  key: string;  // its keyboard shortcut
  help: string;
  sized?: boolean;  // drawn with the brush: takes a size
  shape?: boolean;  // dragged from one point to another, drawn when released
  fillable?: boolean;  // outline or filled
}

export const TOOLS: Tool[] = [
  { id: 'pencil', name: 'Pencil', key: 'B', sized: true, help: 'Draw with the brush. Left button: main colour, right button: second colour.' },
  { id: 'eraser', name: 'Eraser', key: 'E', sized: true, help: 'Turn the pixels off.' },
  { id: 'fill', name: 'Fill', key: 'G', help: 'Fill the area of one colour that you click.' },
  { id: 'picker', name: 'Colour picker', key: 'I', help: 'Take the colour of a pixel. Left button: main colour, right button: second colour.' },
  { id: 'line', name: 'Line', key: 'L', sized: true, shape: true, help: 'Drag from one end to the other.' },
  { id: 'rect', name: 'Rectangle', key: 'R', sized: true, shape: true, fillable: true, help: 'Drag from one corner to the other.' },
  { id: 'ellipse', name: 'Ellipse', key: 'O', sized: true, shape: true, fillable: true, help: 'Drag across the box that holds it.' },
];

/* A tool by its id; an id unknown (kept in the browser by another version): the first tool */
export const tool = (id: ToolId): Tool => TOOLS.find((t) => t.id === id) ?? TOOLS[0];

/* Whether the tool draws with the brush, as set (a filled shape takes no size) */
export const usesSize = (t: Tool, filled: boolean) => !!t.sized && !(t.fillable && filled);

export const MAX_SIZE = MAX_BRUSH;

/* The NES palette, by hue */
export const PALETTE = ['000000', '7c7c7c', 'bcbcbc', 'f8f8f8', 'fcfcfc', 'a80020', 'e40058', 'f85898', 'f8a4c0', 'a81000',
  'f83800', 'f87858', 'f0d0b0', '881400', 'e45c10', 'fca044', 'fce0a8', '503000', 'ac7c00', 'f8b800', 'f8d878',
  '007800', '00b800', 'b8f818', 'd8f878', '006800', '00a800', '58d854', 'b8f8b8', '005800', '00a844', '58f898',
  'b8f8d8', '004058', '008888', '00e8d8', '00fcfc', '0000bc', '0058f8', '3cbcfc', 'a4e4fc', '0000fc', '0078f8',
  '6888fc', 'b8b8f8', '4428bc', '6844fc', '9878f8', 'd8b8f8', '940084', 'd800cc', 'f878f8', 'f8b8f8'];

/* Colours as the page keeps them: 'rrggbb' */
export const rgbOf = (hex: string): Rgb =>
  [parseInt(hex.slice(0, 2), 16), parseInt(hex.slice(2, 4), 16), parseInt(hex.slice(4, 6), 16)];
export const hexOf = ([r, g, b]: Rgb) => [r, g, b].map((v) => v.toString(16).padStart(2, '0')).join('');

/* The settings of the paint tab that the browser keeps */
export interface PaintSettings {
  tool: ToolId;
  size: number;
  filled: boolean;
  primary: string;
  secondary: string;
  grid: boolean;
}

/* The settings read back from the browser: only those known and valid (another version, an entry edited by hand) */
export function keptSettings(value: unknown): Partial<PaintSettings> {
  const v = (value && typeof value === 'object' ? value : {}) as Record<string, unknown>;
  const kept: Partial<PaintSettings> = {};
  if (TOOLS.some((t) => t.id === v.tool)) kept.tool = v.tool as ToolId;
  if (Number.isInteger(v.size) && (v.size as number) >= 1 && (v.size as number) <= MAX_SIZE) kept.size = v.size as number;
  for (const key of ['filled', 'grid'] as const) if (typeof v[key] === 'boolean') kept[key] = v[key] as boolean;
  for (const key of ['primary', 'secondary'] as const) {
    if (typeof v[key] === 'string' && /^[0-9a-f]{6}$/i.test(v[key] as string)) kept[key] = v[key] as string;
  }
  return kept;
}

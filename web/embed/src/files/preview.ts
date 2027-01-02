/* What a file of the card shows, told by its bytes: a drawing of Paint or an icon kept by the display (.zsi: the header
   of zilloscope_web/file_image_store.h), a picture the browser draws, or text. Without the DOM. */
export const PREVIEW_MAX = 2 * 1024 * 1024;
export const HEAD = 4096;  // enough to tell the kind: the rest is read only for a file that can be shown

export type Preview =
  | { kind: 'drawing'; name: string; pixels: Uint8Array<ArrayBuffer> }  // RGB, of the display's size
  | { kind: 'picture'; name: string; type: string; bytes: Uint8Array<ArrayBuffer> }
  | { kind: 'text'; name: string; text: string }
  | { kind: 'none'; name: string; why: string };

const DAMAGED = 'This file is damaged: it cannot be shown.';
const ZSI_HEADER = 9;  // "ZSI1" a drawing or "ZSF1" an icon, saved u32, the name's length u8; then the name

const MAGIC: [string, string][] = [
  ['image/png', '\x89PNG\r\n\x1a\n'], ['image/jpeg', '\xff\xd8\xff'], ['image/gif', 'GIF87a'], ['image/gif', 'GIF89a'],
  ['image/webp', 'RIFF....WEBP'], ['image/bmp', 'BM....\0\0\0\0'],
];
const PICTURE = /\.(png|jpe?g|gif|webp|bmp)$/i;
const TEXT = /\.(txt|md|csv|log|json|ya?ml|xml|html?|svg|ini|cfg|css|js|py|h|c|cpp)$/i;

function starts(bytes: Uint8Array, magic: string): boolean {
  return bytes.length >= magic.length && [...magic].every((char, index) => char === '.' || bytes[index] === char.charCodeAt(0));
}
function pictureType(bytes: Uint8Array): string {
  return MAGIC.find(([, magic]) => starts(bytes, magic))?.[0] ?? '';
}

/* The text of `bytes`, cut maybe; undefined when it is not text */
function textOf(bytes: Uint8Array, name: string): string | undefined {
  // eslint-disable-next-line no-control-regex
  const clean = (text: string) => (/[\u0000-\u0008\u000e-\u001a\u001c-\u001f]/.test(text) ? undefined : text);
  try {
    return clean(new TextDecoder('utf-8', { fatal: true }).decode(bytes, { stream: true }));
  } catch {
    return TEXT.test(name) ? clean(new TextDecoder('windows-1252').decode(bytes)) : undefined;
  }
}

/* `bytes`: the whole file, or its first ones (`whole` false: 'none' is then the last word, another kind a promise) */
export function previewOf(file: string, bytes: Uint8Array<ArrayBuffer>, pixels: number, whole = true): Preview {
  const none = (why: string): Preview => ({ kind: 'none', name: file, why });
  const icon = starts(bytes, 'ZSF1');
  if (icon || starts(bytes, 'ZSI1')) {
    const start = ZSI_HEADER + (bytes[8] ?? 0);
    if (bytes.length < start) return none(DAMAGED);
    const name = new TextDecoder().decode(bytes.subarray(ZSI_HEADER, start)) || file;
    const body = bytes.subarray(start);
    if (!icon) {
      if (whole && body.length !== pixels * 3) {
        return none(body.length && body.length % 3 === 0 ? 'A drawing for a display of another size.' : DAMAGED);
      }
      return { kind: 'drawing', name, pixels: body };
    }
    const type = pictureType(body);
    return type ? { kind: 'picture', name, type, bytes: body } : none(DAMAGED);
  }
  const type = pictureType(bytes);
  if (type) return { kind: 'picture', name: file, type, bytes };
  if (PICTURE.test(file) || /\.zsi$/i.test(file)) return none(DAMAGED);
  const text = textOf(bytes, file);
  return text === undefined ? none('No preview for this kind of file.') : { kind: 'text', name: file, text };
}

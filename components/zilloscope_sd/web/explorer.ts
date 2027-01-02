/* What the Files tab knows without drawing: paths, order, what may be done where, and what it says. Without the DOM. */
import { CardError, type CardEntry } from 'zilloscope/common/card-files';
import { sizeText as roomText } from 'zilloscope/page';

export const LARGE = 50 * 1024 * 1024;  // beyond it, told how long it takes before it starts
/* Before one was seen on this page: a file of 930 KB received by Megazillo over the Wi-Fi took 2 s, 6 s at the slow pace */
export const USUAL_SPEED = 300 * 1024;  // bytes per second

export type SortKey = 'name' | 'size' | 'modified';

export function childPath(folder: string, name: string): string {
  return folder === '/' ? `/${name}` : `${folder}/${name}`;
}
export function parentPath(path: string): string {
  return path.slice(0, path.lastIndexOf('/')) || '/';
}
export function crumbs(path: string): { name: string; path: string }[] {
  const out = [{ name: 'SD', path: '/' }];
  for (const name of path.split('/').filter(Boolean)) out.push({ name, path: childPath(out[out.length - 1].path, name) });
  return out;
}

/* The display's own folder: its files are only downloaded and deleted (card_files.h) */
export function isOwn(path: string): boolean {
  return path.split('/')[1]?.toLowerCase() === 'zilloscope';
}

const collator = new Intl.Collator(undefined, { numeric: true, sensitivity: 'base' });

/* The folders first, whatever the order */
export function sorted(entries: readonly CardEntry[], key: SortKey, down: boolean): CardEntry[] {
  const way = down ? -1 : 1;
  return [...entries].sort((a, b) => Number(b.folder) - Number(a.folder)
    || (key === 'name' ? 0 : way * (a[key] - b[key])) || (key === 'name' ? way : 1) * collator.compare(a.name, b.name));
}

/* Why FAT takes no such name; '' when it does */
export function nameProblem(name: string): string {
  if (!name.trim()) return 'Give a name.';
  // eslint-disable-next-line no-control-regex
  if (/["*/:<>?\\|\u0000-\u001f\u007f]/.test(name)) return 'A name cannot have " * / : < > ? \\ |';
  if (/[. ]$/.test(name)) return 'A name cannot end with a dot or a space.';
  return '';
}

/* Whether `names` of `from` can be moved into `to`: elsewhere, and no folder into itself */
export function canMove(from: string, names: readonly string[], to: string): boolean {
  return to !== from && !isOwn(to) && !names.some((name) => `${to}/`.startsWith(`${childPath(from, name)}/`));
}

export function seconds(bytes: number, speed: number): number {
  return speed > 0 ? Math.ceil(bytes / speed) : 0;
}
export function durationText(time: number): string {
  if (time < 60) return `${Math.max(1, Math.round(time))} s`;
  const minutes = Math.round(time / 60);
  return minutes < 60 ? `${minutes} min` : `${Math.floor(minutes / 60)} h ${String(minutes % 60).padStart(2, '0')}`;
}

/* A file can be of a few bytes, a store's room is not */
export function sizeText(bytes: number): string {
  return bytes < 1024 ? `${bytes} B` : roomText(bytes);
}

export function dateText(modified: number): string {
  if (modified < 315619200) return '';  // before 1980, FAT's first year: no date
  return new Date(modified * 1000).toLocaleString(undefined, { dateStyle: 'short', timeStyle: 'short' });
}

export function plural(count: number, one: string): string {
  return `${count} ${one}${count === 1 ? '' : 's'}`;
}

/* What is lost with the display's own files, '' for the user's */
export function lossText(paths: readonly string[]): string {
  const own = paths.filter(isOwn);
  const lost: string[] = [];
  if (own.some((path) => /\.zsi$/i.test(path))) lost.push('A .zsi file is a drawing of Paint or an icon of the tiles: it is lost.');
  if (own.some((path) => /\.zsp$/i.test(path))) {
    lost.push('A .zsp file holds the pictures of an effect: if this firmware uses it, the effect no longer draws until the file is sent again.');
  }
  return lost.join(' ');
}

/* A file of the display's own that this firmware has no use for (CardFiles.packs(), its others): what it is, and why */
export function useless(path: string): { name: string; why: string } {
  const name = path.slice(path.lastIndexOf('/') + 1);
  if (name.endsWith('.zspart')) return { name, why: 'what is left of a transfer that was cut' };
  return { name: name.replace(/-[0-9a-f]{8}\.zsp$/i, ''), why: 'pictures of an effect, which this firmware does not use' };
}

const REFUSALS: Record<string, string> = {
  no_card: 'the card is not in',
  bad_name: 'the card does not take this name',
  not_found: 'it is no longer there',
  exists: 'this name is already taken',
  not_folder: 'not a folder',
  not_file: 'a folder has this name',
  protected: "the display's own files cannot be changed",
  in_use: 'the display is using it, try again in a moment',
  no_room: 'not enough room on the card',
  too_large: 'over 2 GB',
  unexpected: 'this firmware does not expect this file',
  damaged: 'the file is damaged',
  bad_offset: 'the transfer was cut, try again',
  busy: 'the display is counting or deleting files, try again in a moment',
  failed: 'the card had an error',
  changed: 'the file changed meanwhile',
};
export function problemText(error: unknown): string {
  if (error instanceof CardError) return REFUSALS[error.result] ?? `refused (${error.result})`;
  return error instanceof TypeError ? 'the display does not answer' : String((error as Error)?.message ?? error);
}

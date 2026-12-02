/* The page's light or dark theme: chosen with the header's button, kept in the browser, the system's by default. Set
   on <html> (data-theme, color-scheme): the colour variables of page.html follow it, and so do the native controls,
   the browser's colours of ESPHome's tab (Canvas, CanvasText) and ESPHome's own interface (esphome-tab). page.html
   sets it before the page is drawn, from the same key. */
export type Theme = 'dark' | 'light';

const KEY = 'zilloscope-theme';
const listeners = new Set<(theme: Theme) => void>();

export function currentTheme(): Theme {
  const saved = localStorage.getItem(KEY);
  if (saved === 'dark' || saved === 'light') return saved;
  return matchMedia('(prefers-color-scheme: light)').matches ? 'light' : 'dark';
}

export function setTheme(theme: Theme): void {
  localStorage.setItem(KEY, theme);
  applyTheme(theme);
  for (const listener of listeners) listener(theme);
}

export function applyTheme(theme = currentTheme()): void {
  document.documentElement.dataset.theme = theme;
  document.documentElement.style.colorScheme = theme;
}

export function onTheme(listener: (theme: Theme) => void): () => void {
  listeners.add(listener);
  return () => listeners.delete(listener);
}

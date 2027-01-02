/* The page's tabs, in their order: those /zilloscope/info lists (its tabs: components/zilloscope_web, page_tabs), each
   declared by the display's components (registry.py, Tab: the core's home tab, a feature's, Setup, an extension's).
   The page has an element for some of them (views.ts), a module of the component's brings another's (view); one without
   either is shown by a generic one, with its description.
   One that names a volume (the memory card's files) is there only while the volume is: `volumes`, the names of those
   the display last told (storageVolumes), none known before.
   Without the DOM: the tests read it as it is. */
import type { ExtensionTab, Info } from './channel';

export interface PageTab {
  name: string;
  label: string;
  description: string;
  view?: string;  // the element of its own module, /zilloscope/tabs/<name>.js
}

export function pageTabs(info: Info, volumes: readonly string[] = []): PageTab[] {
  const tabs: PageTab[] = [];
  for (const tab of info.tabs ?? []) {
    if (!isTab(tab) || tabs.some((t) => t.name === tab.name)) continue;  // malformed, or a name given twice
    if (tab.volume && !volumes.includes(tab.volume)) continue;
    tabs.push({ name: tab.name, label: tab.label, description: tab.description ?? '', ...(tab.view ? { view: tab.view } : {}) });
  }
  return tabs;
}

/* The volumes there, of the storage feature's ITEMS (storage_feature.h) */
export function storageVolumes(items: Uint8Array): string[] {
  const { volumes } = JSON.parse(new TextDecoder().decode(items)) as { volumes?: { name: string }[] };
  return (volumes ?? []).map(({ name }) => name);
}

function isTab(tab: ExtensionTab): boolean {
  return typeof tab?.name === 'string' && tab.name !== '' && typeof tab.label === 'string' && tab.label !== '';
}

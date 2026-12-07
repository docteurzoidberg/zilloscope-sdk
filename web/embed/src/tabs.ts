/* The page's tabs: one per feature of the web channel the display has (/zilloscope/info features, features.ts), then
   one per tab a compiled extension brings (/zilloscope/info tabs: components/zilloscope/registry.py, Tab), named by its
   extension. An extension's tab the page has no element for is shown by a generic one, with its description. Without
   the DOM: the tests read it as it is. */
import type { ExtensionTab, Info } from './channel';

export interface PageTab {
  name: string;
  label: string;
  description: string;
  /* brought by an extension (its name), rather than a feature of the channel */
  extension: boolean;
}

export function pageTabs(info: Info, features: { name: string; label: string }[]): PageTab[] {
  const tabs: PageTab[] = features.filter((f) => info.features.includes(f.name))
    .map((f) => ({ name: f.name, label: f.label, description: '', extension: false }));
  for (const tab of info.tabs ?? []) {
    if (!isTab(tab) || tabs.some((t) => t.name === tab.name)) continue;  // a feature of the same name wins
    tabs.push({ name: tab.name, label: tab.label, description: tab.description ?? '', extension: true });
  }
  return tabs;
}

function isTab(tab: ExtensionTab): boolean {
  return typeof tab?.name === 'string' && tab.name !== '' && typeof tab.label === 'string' && tab.label !== '';
}

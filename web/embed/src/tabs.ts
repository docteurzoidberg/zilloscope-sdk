/* The page's tabs, in their order: those /zilloscope/info lists (its tabs: components/zilloscope_web, page_tabs), each
   declared by the display's components (registry.py, Tab: the core's home tab, a feature's, Setup, an extension's).
   The page has an element for some of them (views.ts); another is shown by a generic one, with its description.
   Without the DOM: the tests read it as it is. */
import type { ExtensionTab, Info } from './channel';

export interface PageTab {
  name: string;
  label: string;
  description: string;
}

export function pageTabs(info: Info): PageTab[] {
  const tabs: PageTab[] = [];
  for (const tab of info.tabs ?? []) {
    if (!isTab(tab) || tabs.some((t) => t.name === tab.name)) continue;  // malformed, or a name given twice
    tabs.push({ name: tab.name, label: tab.label, description: tab.description ?? '' });
  }
  return tabs;
}

function isTab(tab: ExtensionTab): boolean {
  return typeof tab?.name === 'string' && tab.name !== '' && typeof tab.label === 'string' && tab.label !== '';
}

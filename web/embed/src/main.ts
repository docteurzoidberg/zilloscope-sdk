/* The display's own web page (components/zilloscope_web): what the display is and offers (/zilloscope/info), its web
   channel, then the page's shell. Built into one file, components/zilloscope_web/page.html (npm run embed). */
import { Channel, loadInfo } from './channel';
import './elements/app';
import { applyTheme } from './theme';

applyTheme();

const root = document.getElementById('app')!;
try {
  const info = await loadInfo();
  document.title = info.name;
  const channel = new Channel(info);
  const app = document.createElement('zs-app') as HTMLElement & { channel: Channel };
  app.channel = channel;
  root.replaceChildren(app);
  channel.start();
} catch (e) {
  root.textContent = `The display does not answer (${e}). Reload the page to try again.`;
}

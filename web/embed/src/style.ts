/* The page's look, "retro studio" (mockup E of PLAN-WEB): 8-bit console panels with a thick border, a hard shadow
   and their title cut into the border; chunky bevelled buttons; monospace capitals. Shared by the elements; the
   colours are variables of page.html, dark or light (theme.ts). */
import { css } from 'lit';

export const theme = css`
  :host {
    color: var(--ink);
    font: 700 13px/1.3 ui-monospace, 'Cascadia Mono', Consolas, 'DejaVu Sans Mono', monospace;
    letter-spacing: 0.04em;
  }
  * { box-sizing: border-box; }
  [hidden] { display: none !important; }
  svg { shape-rendering: crispEdges; flex: none; }
  button, input, select, label { font: inherit; color: inherit; letter-spacing: inherit; }

  .panel {
    position: relative;
    background: var(--panel);
    border: 4px solid var(--ink);
    box-shadow: 6px 6px 0 var(--dark);
  }
  .panel > .title {
    position: absolute; top: -11px; left: 10px; padding: 0 6px;
    font-size: 11px; line-height: 1.4; background: var(--panel); text-transform: uppercase;
  }

  .btn {
    display: inline-flex; align-items: center; justify-content: center; gap: 6px;
    background: var(--button); border: 3px solid var(--dark); border-radius: 0; box-shadow: var(--bevel);
    padding: 5px 10px; cursor: pointer; text-transform: uppercase; font-weight: 700;
  }
  .btn:hover { background: var(--button-hover); }
  .btn:active { transform: translate(1px, 1px); }
  .btn.on { background: var(--on); color: #fff; box-shadow: var(--bevel-on); }
  .btn:disabled { opacity: 0.45; cursor: default; transform: none; }
  .btn svg { width: 18px; height: 18px; }
`;

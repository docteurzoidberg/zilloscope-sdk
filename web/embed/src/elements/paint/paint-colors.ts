/* The colours, below the display: the main one (left button) over the second one (right button), each opening the
   browser's colour picker, a button to swap them, and the palette (left click: main, right click: second).
   Event: colors-change (detail: { primary, secondary }, as 'rrggbb'). */
import { LitElement, css, html } from 'lit';

import { emit } from '../../events';
import { icons } from '../../icons';
import { theme } from '../../style';
import { PALETTE } from '../../paint/tools';

export interface Colors {
  primary: string;
  secondary: string;
}

export class PaintColors extends LitElement {
  static properties = {
    primary: {},
    secondary: {},
  };

  declare primary: string;
  declare secondary: string;

  constructor() {
    super();
    this.primary = 'f83800';
    this.secondary = '000000';
  }

  private change(colors: Partial<Colors>): void {
    emit<Colors>(this, 'colors-change', { primary: this.primary, secondary: this.secondary, ...colors });
  }

  private swatch(which: keyof Colors, title: string) {
    return html`<label class="swatch ${which}" style=${`background:#${this[which]}`} title=${title}>
      <input type="color" .value=${'#' + this[which]}
        @input=${(e: Event) => this.change({ [which]: (e.target as HTMLInputElement).value.slice(1) })}></label>`;
  }

  render() {
    return html`<div class="panel"><span class="title">Colors</span>
      <div class="swatches">
        ${this.swatch('primary', 'Main colour (left button): click for any colour')}
        ${this.swatch('secondary', 'Second colour (right button): click for any colour')}
        <button class="swap" title="Swap the colours (X)" aria-label="Swap the colours"
          @click=${() => this.change({ primary: this.secondary, secondary: this.primary })}>${icons.swap}</button>
      </div>
      <div class="codes"><span>main #${this.primary}</span><span>second #${this.secondary}</span></div>
      <div class="palette">${PALETTE.map((c) => html`<button style=${`background:#${c}`}
        title=${`#${c}: left click main, right click second`}
        class=${`${c === this.primary ? 'primary-on' : ''} ${c === this.secondary ? 'secondary-on' : ''}`}
        @click=${() => this.change({ primary: c })}
        @contextmenu=${(e: Event) => { e.preventDefault(); this.change({ secondary: c }); }}></button>`)}</div>
    </div>`;
  }

  static styles = [theme, css`
    :host { display: block; }
    .panel { display: flex; align-items: center; gap: 16px; padding: 12px 14px 10px; }
    .swatches { position: relative; width: 64px; height: 64px; flex: none; }
    .swatch { position: absolute; width: 42px; height: 42px; border: 3px solid #fff; box-shadow: 3px 3px 0 var(--dark); cursor: pointer; }
    .swatch input { position: absolute; opacity: 0; width: 0; height: 0; pointer-events: none; }
    .primary { left: 0; top: 0; z-index: 2; }
    .secondary { right: 0; bottom: 0; }
    .swap { position: absolute; right: -10px; top: -10px; background: none; border: 0; padding: 0; cursor: pointer; color: var(--dim); }
    .swap svg { width: 16px; height: 16px; }
    .codes { display: grid; gap: 2px; font-size: 11px; font-weight: 400; min-width: 112px; }
    .palette { flex: 1; min-width: 0; display: grid; grid-template-columns: repeat(auto-fill, 20px); grid-auto-rows: 20px;
      gap: 3px; justify-content: center; }
    .palette button { border: 0; padding: 0; cursor: pointer; box-shadow: inset 0 0 0 2px var(--dark); }
    .palette .primary-on { outline: 3px solid #fff; position: relative; z-index: 1; }
    .palette .secondary-on { outline: 3px dashed #fff; }
    /* A phone: the palette on two rows that scroll */
    @media (max-width: 860px) {
      .panel { padding: 10px; gap: 10px; }
      .codes { display: none; }
      .swatches { width: 54px; height: 54px; }
      .swatch { width: 36px; height: 36px; }
      .palette { grid-template-columns: none; grid-template-rows: repeat(2, 24px); grid-auto-flow: column;
        grid-auto-columns: 24px; justify-content: start; overflow-x: auto; scrollbar-width: none; }
    }
  `];
}

customElements.define('zs-paint-colors', PaintColors);

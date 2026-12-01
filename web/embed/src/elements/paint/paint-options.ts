/* The options of the selected tool, above the display: its name, the brush size, outline or filled for the shapes,
   and what the tool does.
   Events: size-change (detail: the size), filled-change (detail: true for filled). */
import { LitElement, css, html, nothing } from 'lit';

import { emit } from '../../events';
import { icons } from '../../icons';
import { theme } from '../../style';
import { MAX_SIZE, tool, usesSize, type ToolId } from '../../paint/tools';

export class PaintOptions extends LitElement {
  static properties = {
    tool: {},
    size: { type: Number },
    filled: { type: Boolean },
  };

  declare tool: ToolId;
  declare size: number;
  declare filled: boolean;

  constructor() {
    super();
    this.tool = 'pencil';
    this.size = 2;
    this.filled = false;
  }

  render() {
    const t = tool(this.tool);
    const dot = Math.min(22, 3 + this.size * 1.2);
    return html`<div class="panel">
      <span class="name">${icons[t.id]}<b>${t.name}</b></span>
      ${usesSize(t, this.filled) ? html`<label class="size">Size
        <input type="range" min="1" max=${MAX_SIZE} .value=${String(this.size)}
          @input=${(e: Event) => emit(this, 'size-change', Number((e.target as HTMLInputElement).value))}>
        <output>${this.size}</output><span class="dot" style=${`--d:${dot}px`}></span></label>` : nothing}
      ${t.fillable ? html`<span class="fill">
        <button class="btn ${this.filled ? '' : 'on'}" @click=${() => emit(this, 'filled-change', false)}>Outline</button>
        <button class="btn ${this.filled ? 'on' : ''}" @click=${() => emit(this, 'filled-change', true)}>Filled</button></span>` : nothing}
      <span class="help">${t.help}</span>
    </div>`;
  }

  static styles = [theme, css`
    :host { display: block; max-width: 100%; }
    .panel { display: flex; align-items: center; gap: 16px; padding: 6px 14px; min-height: 44px; text-transform: uppercase; }
    .name, .size, .fill { display: inline-flex; align-items: center; gap: 6px; flex: none; }
    .name { color: var(--accent); }
    .size { gap: 8px; }
    input[type=range] { width: 120px; accent-color: var(--on); }
    output { min-width: 1.5em; }
    .dot { width: 22px; height: 22px; display: inline-grid; place-items: center; }
    .dot::after { content: ''; width: var(--d); height: var(--d); border-radius: 50%; background: currentColor; }
    .fill .btn { padding: 3px 8px; font-size: 11px; }
    .help { font-weight: 400; color: var(--dim); white-space: nowrap; overflow: hidden; text-overflow: ellipsis;
      text-transform: none; max-width: 380px; }
    @media (max-width: 860px) {
      .help, .name b { display: none; }
    }
  `];
}

customElements.define('zs-paint-options', PaintOptions);

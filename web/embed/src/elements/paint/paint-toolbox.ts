/* The toolbox: the drawing tools, the shapes, then the actions (undo, redo, clear, the LEDs apart). A column on the
   left, a row at the bottom on a phone.
   Events: tool-select (detail: the tool's id), undo, redo, clear, grid-toggle. */
import { LitElement, css, html } from 'lit';

import { emit } from '../../events';
import { icons, type IconName } from '../../icons';
import { theme } from '../../style';
import { TOOLS, type Tool, type ToolId } from '../../paint/tools';

export class PaintToolbox extends LitElement {
  static properties = {
    tool: {},
    grid: { type: Boolean },
    canUndo: { type: Boolean },
    canRedo: { type: Boolean },
  };

  declare tool: ToolId;
  declare grid: boolean;
  declare canUndo: boolean;
  declare canRedo: boolean;

  constructor() {
    super();
    this.tool = 'pencil';
    this.grid = true;
    this.canUndo = false;
    this.canRedo = false;
  }

  private toolButton(t: Tool) {
    const on = this.tool === t.id;
    return html`<button class="btn ${on ? 'on' : ''}" title="${t.name} (${t.key})" aria-label=${t.name} aria-pressed=${on}
      @click=${() => emit(this, 'tool-select', t.id)}>${icons[t.id]}<kbd>${t.key}</kbd></button>`;
  }

  private action(icon: IconName, label: string, event: string, options: { disabled?: boolean; on?: boolean } = {}) {
    return html`<button class="btn ${options.on ? 'on' : ''}" title=${label} aria-label=${label} ?disabled=${options.disabled}
      @click=${() => emit(this, event)}>${icons[icon]}</button>`;
  }

  render() {
    return html`<div class="panel"><span class="title">Tools</span>
      <div class="box">
        <div class="group">${TOOLS.filter((t) => !t.shape).map((t) => this.toolButton(t))}</div>
        <div class="group">${TOOLS.filter((t) => t.shape).map((t) => this.toolButton(t))}</div>
        <div class="group">
          ${this.action('undo', 'Undo (Ctrl+Z)', 'undo', { disabled: !this.canUndo })}
          ${this.action('redo', 'Redo (Ctrl+Y)', 'redo', { disabled: !this.canRedo })}
          ${this.action('clear', 'Clear the display', 'clear')}
          ${this.action('grid', 'Show the LEDs apart', 'grid-toggle', { on: this.grid })}
        </div>
      </div>
    </div>`;
  }

  static styles = [theme, css`
    :host { display: block; }
    .panel { padding: 14px 8px 8px; }
    .box, .group { display: flex; flex-direction: column; }
    .box { gap: 10px; }
    .group { gap: 4px; }
    .group + .group { border-top: 3px dashed var(--dash); padding-top: 10px; }
    .btn { position: relative; padding: 8px; }
    .btn svg { width: 22px; height: 22px; }
    kbd { position: absolute; right: 3px; bottom: 2px; font: inherit; font-size: 8px; color: var(--accent); }
    .on kbd { color: #fff; }
    @media (max-width: 860px) {
      .panel { padding: 14px 6px 6px; }
      .box, .group { flex-direction: row; }
      .box { overflow-x: auto; scrollbar-width: none; }
      .group + .group { border-top: 0; padding-top: 0; border-left: 3px dashed var(--dash); padding-left: 8px; }
      .btn { padding: 7px; }
    }
  `];
}

customElements.define('zs-paint-toolbox', PaintToolbox);

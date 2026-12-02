/* The drawer of the images kept in this browser: save the drawing, import a picture, export the drawing as PNG; the
   list (click: shown on the display).
   Events: image-save, image-import (detail: the File), image-export, image-show and image-delete (detail: the
   SavedImage), files-closed. */
import { LitElement, css, html, nothing } from 'lit';

import { emit } from '../../events';
import { icons } from '../../icons';
import { theme } from '../../style';
import type { SavedImage } from '../../paint/gallery';

export class PaintFiles extends LitElement {
  static properties = {
    images: { attribute: false },
  };

  declare images: SavedImage[];

  constructor() {
    super();
    this.images = [];
  }

  private picked(event: Event): void {
    const input = event.target as HTMLInputElement;
    const file = input.files?.[0];
    input.value = '';
    if (file) emit(this, 'image-import', file);
  }

  private deleteClicked(image: SavedImage, event: Event): void {
    event.stopPropagation();
    emit(this, 'image-delete', image);
  }

  render() {
    return html`<aside class="panel"><span class="title">Images in this browser</span>
      <button class="close" title="Close" aria-label="Close" @click=${() => emit(this, 'files-closed')}>${icons.close}</button>
      <div class="scroll">
        <div class="actions">
          <button class="btn" title="Keep the drawing in this browser" @click=${() => emit(this, 'image-save')}>${icons.save}Save</button>
          <label class="btn" title="Show a picture on the display, and keep it">${icons.import}Import
            <input type="file" accept="image/*" hidden @change=${this.picked}></label>
          <button class="btn" title="Download the drawing as PNG" @click=${() => emit(this, 'image-export')}>${icons.export}Export</button>
        </div>
        ${this.images.length ? nothing : html`<p class="empty">No image yet: save the drawing, or import a picture.</p>`}
        <ul>${this.images.map((image) => html`<li title="Show it on the display" @click=${() => emit(this, 'image-show', image)}>
          <img alt="" src=${image.png}><span>${image.name}</span>
          <button class="del" title="Delete" aria-label="Delete" @click=${(e: Event) => this.deleteClicked(image, e)}>${icons.trash}</button>
        </li>`)}</ul>
      </div>
    </aside>`;
  }

  static styles = [theme, css`
    :host { display: block; }
    .panel { height: 100%; padding: 22px 0 12px 12px; display: flex; flex-direction: column; }
    .close { position: absolute; top: 4px; right: 4px; background: none; border: 0; cursor: pointer; padding: 2px; color: var(--dim); }
    .close svg { width: 16px; height: 16px; }
    .scroll { flex: 1; min-height: 0; overflow-y: auto; padding-right: 12px; }
    .actions { display: flex; flex-wrap: wrap; gap: 6px; margin-bottom: 12px; }
    .actions .btn { font-size: 11px; padding: 4px 8px; }
    .empty { color: var(--dim); font-weight: 400; }
    ul { list-style: none; margin: 0; padding: 0; display: grid; gap: 8px; }
    li { display: grid; grid-template-columns: 1fr auto; align-items: center; gap: 4px; padding: 5px; cursor: pointer;
      background: var(--field); border: 3px solid transparent; }
    li:hover { border-color: var(--on); }
    img { grid-column: 1 / -1; width: 100%; image-rendering: pixelated; background: #000; display: block; }
    li span { font-size: 11px; font-weight: 400; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
    .del { background: none; border: 0; cursor: pointer; color: var(--dim); padding: 2px; }
    .del svg { width: 15px; height: 15px; }
  `];
}

customElements.define('zs-paint-files', PaintFiles);

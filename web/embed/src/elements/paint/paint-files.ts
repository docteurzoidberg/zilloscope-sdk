/* The drawer of the kept images: where (this browser, the add-on's gallery: a tab each when there are several), save
   the drawing, import a picture, export the drawing as PNG; the list (click: shown on the display).
   Events: store-select (detail: the store's id), image-save, image-import (detail: the File), image-export,
   image-show and image-delete (detail: the StoredImage), files-closed. */
import { LitElement, css, html, nothing } from 'lit';

import { emit } from '../../events';
import { icons } from '../../icons';
import { theme } from '../../style';
import type { StoredImage } from '../../paint/stores';

export interface StoreTab {
  id: string;
  label: string;
  title: string;
}

const kb = (bytes: number) => `${Math.round(bytes / 1024)} KB`;

export class PaintFiles extends LitElement {
  static properties = {
    images: { attribute: false },
    stores: { attribute: false },
    store: {},
    loading: { type: Boolean },
    room: { attribute: false },
  };

  declare images: StoredImage[];
  declare stores: StoreTab[];
  declare store: string;
  declare loading: boolean;
  declare room: { used: number; total: number } | undefined;

  constructor() {
    super();
    this.images = [];
    this.stores = [];
    this.store = 'browser';
    this.loading = false;
  }

  private picked(event: Event): void {
    const input = event.target as HTMLInputElement;
    const file = input.files?.[0];
    input.value = '';
    if (file) emit(this, 'image-import', file);
  }

  private deleteClicked(image: StoredImage, event: Event): void {
    event.stopPropagation();
    emit(this, 'image-delete', image);
  }

  render() {
    const current = this.stores.find((s) => s.id === this.store);
    return html`<aside class="panel"><span class="title">${current?.title ?? 'Images'}</span>
      <button class="close" title="Close" aria-label="Close" @click=${() => emit(this, 'files-closed')}>${icons.close}</button>
      <div class="scroll">
        ${this.stores.length > 1 ? html`<div class="stores" role="tablist">${this.stores.map((s) => html`<button role="tab"
          class=${s.id === this.store ? 'btn on' : 'btn'} aria-selected=${s.id === this.store}
          @click=${() => emit(this, 'store-select', s.id)}>${s.label}</button>`)}</div>` : nothing}
        <div class="actions">
          <button class="btn" title="Keep the drawing here" @click=${() => emit(this, 'image-save')}>${icons.save}Save</button>
          <label class="btn" title="Show a picture on the display, and keep it">${icons.import}Import
            <input type="file" accept="image/*" hidden @change=${this.picked}></label>
          <button class="btn" title="Download the drawing as PNG" @click=${() => emit(this, 'image-export')}>${icons.export}Export</button>
        </div>
        ${this.room?.total ? html`<p class="room" title="Room used on the display">
          <span class="bar"><span style=${`width: ${Math.min(100, (100 * this.room.used) / this.room.total).toFixed(1)}%`}></span></span>
          ${kb(this.room.used)} of ${kb(this.room.total)}</p>` : nothing}
        ${this.loading ? html`<p class="empty">loading...</p>`
          : this.images.length ? nothing : html`<p class="empty">No image yet: save the drawing, or import a picture.</p>`}
        <ul>${this.images.map((image) => html`<li class=${image.otherSize ? 'other' : ''}
          title=${image.otherSize ? 'Saved for another size of the display: it can only be deleted' : 'Show it on the display'}
          role=${image.otherSize ? nothing : 'button'} tabindex=${image.otherSize ? nothing : '0'}
          @click=${() => { if (!image.otherSize) emit(this, 'image-show', image); }}
          @keydown=${(e: KeyboardEvent) => {
            if (image.otherSize || e.target !== e.currentTarget || (e.key !== 'Enter' && e.key !== ' ')) return;
            e.preventDefault();
            emit(this, 'image-show', image);
          }}>
          ${image.otherSize ? html`<span class="size">another size</span>` : html`<img alt="" loading="lazy" src=${image.png}>`}
          <span>${image.name}</span>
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
    .stores { display: flex; gap: 4px; margin-bottom: 10px; }
    .stores .btn { flex: 1; font-size: 11px; padding: 3px 6px; }
    .actions { display: flex; flex-wrap: wrap; gap: 6px; margin-bottom: 12px; }
    .actions .btn { font-size: 11px; padding: 4px 8px; }
    .empty { color: var(--dim); font-weight: 400; }
    .room { display: flex; align-items: center; gap: 8px; margin: -4px 0 12px; font-size: 11px; font-weight: 400; color: var(--dim); }
    .bar { flex: 1; height: 8px; background: var(--field); border: 2px solid var(--dark); }
    .bar span { display: block; height: 100%; background: var(--on); }
    ul { list-style: none; margin: 0; padding: 0; display: grid; gap: 8px; }
    li { display: grid; grid-template-columns: 1fr auto; align-items: center; gap: 4px; padding: 5px; cursor: pointer;
      background: var(--field); border: 3px solid transparent; }
    li:hover, li:focus-visible { border-color: var(--on); outline: none; }
    li.other { cursor: default; }
    li.other:hover { border-color: transparent; }
    .size { grid-column: 1 / -1; padding: 12px 0; text-align: center; color: var(--dim); background: #000; }
    img { grid-column: 1 / -1; width: 100%; image-rendering: pixelated; background: #000; display: block; }
    li span { font-size: 11px; font-weight: 400; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
    .del { background: none; border: 0; cursor: pointer; color: var(--dim); padding: 2px; }
    .del svg { width: 15px; height: 15px; }
  `];
}

customElements.define('zs-paint-files', PaintFiles);

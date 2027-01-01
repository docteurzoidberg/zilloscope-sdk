/* The drawer of the kept images: where (this browser, the add-on's gallery: a tab each when there are several), save
   the drawing, import a picture, export the drawing as PNG; the list (click: shown on the display).
   Events: store-select (detail: the store's id), image-save, image-import (detail: the File), image-export,
   image-show and image-delete (detail: the StoredImage), files-closed. The thumbnails of the display's images are
   read when they come into view (thumbnail), one by one by the store. */
import { LitElement, css, html, nothing } from 'lit';

import { emit } from '../../events';
import { icons } from '../../icons';
import { theme } from '../../style';
import { sizeText, volumeLabel, type DeviceVolume, type StoredImage } from '../../paint/stores';

export interface StoreTab {
  id: string;
  label: string;
  title: string;
}


export class PaintFiles extends LitElement {
  static properties = {
    images: { attribute: false },
    stores: { attribute: false },
    store: {},
    loading: { type: Boolean },
    room: { attribute: false },
    volumes: { attribute: false },
    thumbnail: { attribute: false },
  };

  declare images: StoredImage[];
  declare stores: StoreTab[];
  declare store: string;
  declare loading: boolean;
  declare room: { used: number; total: number } | undefined;
  /* The display's volumes, when it has more than one: a room line each */
  declare volumes: DeviceVolume[] | undefined;
  /* The png of a lazy image (its store's thumbnail()) */
  declare thumbnail: ((image: StoredImage) => Promise<string>) | undefined;
  private readonly drawn = new WeakMap<StoredImage, string>();
  private readonly unreadable = new WeakMap<StoredImage, string>();
  private readonly asked = new WeakSet<StoredImage>();
  private observer?: IntersectionObserver;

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

  disconnectedCallback(): void {
    super.disconnectedCallback();
    this.observer?.disconnect();
    this.observer = undefined;
  }

  /* Each thumbnail not read yet, watched until it comes into view (none while the drawer is hidden) */
  updated(): void {
    const scroll = this.renderRoot.querySelector('.scroll');
    if (!scroll || typeof IntersectionObserver === 'undefined') return;
    this.observer ??= new IntersectionObserver((entries) => {
      for (const entry of entries) {
        if (!entry.isIntersecting) continue;
        this.observer!.unobserve(entry.target);
        this.read((entry.target as HTMLElement & { image: StoredImage }).image);
      }
    }, { root: scroll, rootMargin: '200px 0px' });
    for (const placeholder of this.renderRoot.querySelectorAll<HTMLElement & { image: StoredImage }>('.thumb'))
      if (!this.asked.has(placeholder.image)) this.observer.observe(placeholder);
  }

  private read(image: StoredImage): void {
    if (!this.thumbnail || this.asked.has(image)) return;
    this.asked.add(image);
    this.thumbnail(image).then((png) => this.drawn.set(image, png), (e: Error) => this.unreadable.set(image, e.message))
      .finally(() => this.requestUpdate());
  }

  private roomLine(room: { used: number; total: number }, title: string, label: string) {
    if (!room.total) return nothing;
    return html`<p class="room" title=${title}>
      <span class="bar"><span style=${`width: ${Math.min(100, (100 * room.used) / room.total).toFixed(1)}%`}></span></span>
      ${label}${sizeText(room.used)} of ${sizeText(room.total)}</p>`;
  }

  private picture(image: StoredImage) {
    if (image.otherSize) return html`<span class="size">another size</span>`;
    const png = image.png || this.drawn.get(image);
    if (png) return html`<img alt="" loading="lazy" src=${png}>`;
    const problem = this.unreadable.get(image);
    if (problem !== undefined) return html`<span class="size" title=${problem}>unreadable</span>`;
    return html`<span class="thumb" .image=${image}></span>`;
  }

  render() {
    const current = this.stores.find((s) => s.id === this.store);
    const several = (this.volumes?.length ?? 0) > 1;
    const target = this.volumes?.find((v) => v.default);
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
        ${several
          ? html`${target ? html`<p class="target">Save and Import go to: <b>${volumeLabel(target.name)}</b></p>` : nothing}
            ${this.volumes!.map((v) => this.roomLine(v, `Room used: ${volumeLabel(v.name)}`, `${volumeLabel(v.name)}: `))}`
          : this.room?.total ? this.roomLine(this.room, 'Room used on the display', '') : nothing}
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
          ${this.picture(image)}
          <span>${image.name}${several && image.volume ? html` <span class="tag" title=${`Kept on: ${volumeLabel(image.volume)}`}>${image.volume === 'sd'
            ? 'SD' : volumeLabel(image.volume)}</span>` : nothing}</span>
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
    .tag { font-size: 9px; padding: 0 3px; border: 1px solid var(--dim); border-radius: 3px; color: var(--dim); }
    .target { margin: 0 0 12px; font-size: 11px; font-weight: 400; }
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
    .thumb { grid-column: 1 / -1; height: 48px; background: #000; display: block; }
    li span { font-size: 11px; font-weight: 400; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
    .del { background: none; border: 0; cursor: pointer; color: var(--dim); padding: 2px; }
    .del svg { width: 15px; height: 15px; }
  `];
}

customElements.define('zs-paint-files', PaintFiles);

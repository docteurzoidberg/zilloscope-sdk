/* The Files tab: the memory card's files (common/card-files.ts). Folders and their path, order, room left, files sent
   (several, dropped too) and downloaded, shown (preview.ts), renamed, moved, deleted, folders made. A module of its own, files.js, that only
   a display with a card reader has and that the page loads when the tab is first opened (elements/module-tab.ts). */
import { LitElement, css, html, nothing } from 'lit';

import { CardError, CardFiles, uploadToken, type CardEntry, type CardJob } from '../../../common/card-files';
import type { Channel } from '../channel';
import { icons } from '../icons';
import { theme } from '../style';
import {
  LARGE, USUAL_SPEED, canMove, childPath, crumbs, dateText, durationText, isOwn, lossText, nameProblem, plural, problemText, seconds,
  sizeText, sorted, useless, type SortKey,
} from './explorer';
import { HEAD, PREVIEW_MAX, previewOf, type Preview } from './preview';

/* A question over the page: resolved with the text of its field ('' without one), or null */
interface Question {
  title: string;
  lines: string[];
  action: string;
  value?: string;
  check?: (value: string) => string;
  choices?: { value: string; name: string; detail: string }[];  // none ticked at first; those ticked, in `ticked`
  ticked?: Set<string>;
  answer: (value: string | null) => void;
}

interface Task {
  kind: 'send' | 'get';
  name: string;
  path: string;
  size: number;
  done: number;
  state: 'waiting' | 'running' | 'exists' | 'failed';
  problem: string;
  file?: File;
  replace: boolean;
  stop: AbortController;
  speed: number;
}

/* The file shown over the page; `content` once read, `url` its picture's address */
interface Shown {
  entry: CardEntry;
  path: string;
  content?: Preview;
  url?: string;
  stop: AbortController;
}

export class FilesView extends LitElement {
  static properties = {
    channel: { attribute: false },
    active: { type: Boolean },
    path: { state: true },
    entries: { state: true },
    free: { state: true },
    idle: { state: true },
    loading: { state: true },
    problem: { state: true },
    status: { state: true },
    order: { state: true },
    chosen: { state: true },
    moving: { state: true },
    tasks: { state: true },
    question: { state: true },
    dropping: { state: true },
    shown: { state: true },
  };

  declare channel: Channel;  // the display's size, for the drawings
  declare active: boolean;
  declare path: string;
  declare entries: CardEntry[];
  declare free: number;
  declare idle: { path: string; size: number }[];  // the display's own files of no use to its firmware
  declare loading: boolean;
  declare problem: string;
  declare status: string;  // what is being counted or deleted
  declare order: { key: SortKey; down: boolean };
  declare chosen: ReadonlySet<string>;  // names, in this folder
  declare moving: { from: string; names: string[] } | null;
  declare tasks: Task[];
  declare question: Question | null;
  declare dropping: boolean;
  declare shown: Shown | null;

  private readonly card = new CardFiles();
  private listed = 0;  // the last list asked: an older one's answer is dropped
  private running = false;
  private speeds = { send: USUAL_SPEED, get: USUAL_SPEED };
  private readonly leaving = (event: BeforeUnloadEvent) => {
    if (this.tasks.some((task) => task.state === 'running' || task.state === 'waiting')) event.preventDefault();
  };

  constructor() {
    super();
    this.active = false;
    this.path = '/';
    this.entries = [];
    this.free = 0;
    this.idle = [];
    this.loading = true;
    this.problem = '';
    this.status = '';
    this.order = { key: 'name', down: false };
    this.chosen = new Set();
    this.moving = null;
    this.tasks = [];
    this.question = null;
    this.dropping = false;
    this.shown = null;
  }

  connectedCallback(): void {
    super.connectedCallback();
    window.addEventListener('beforeunload', this.leaving);
  }
  /* The card went, and the tab with it */
  disconnectedCallback(): void {
    super.disconnectedCallback();
    window.removeEventListener('beforeunload', this.leaving);
    for (const task of this.tasks) task.stop.abort();
    this.tasks = [];
    this.reply(null);
    this.hide();
  }

  updated(changed: Map<string, unknown>): void {
    if (changed.has('active') && this.active) void this.open(this.path);
    const canvas = this.renderRoot.querySelector('canvas');
    if (canvas && this.shown?.content?.kind === 'drawing') draw(canvas, this.shown.content.pixels);
    const dialog = this.renderRoot.querySelector('dialog');
    if (dialog && !dialog.open) {
      dialog.showModal();
      const field = dialog.querySelector<HTMLInputElement>('.text');
      const dot = field?.value.lastIndexOf('.') ?? -1;
      field?.setSelectionRange(0, dot > 0 ? dot : field.value.length);  // the name without its extension
    }
  }

  // ---- what is shown

  private async open(path: string): Promise<void> {
    const number = ++this.listed;
    if (path !== this.path) {
      this.entries = [];
      this.chosen = new Set();
      this.problem = '';
    }
    this.path = path;
    this.loading = true;
    try {
      const entries = await this.card.list(path);
      const { free } = await this.card.info('/');
      const { others } = await this.card.packs();
      if (number !== this.listed) return;
      this.entries = entries;
      this.free = free;
      this.idle = others;
      this.chosen = new Set([...this.chosen].filter((name) => entries.some((entry) => entry.name === name)));
    } catch (error) {
      if (number !== this.listed) return;
      if (path !== '/' && error instanceof CardError && error.result === 'not_found') {
        await this.open('/');
        this.problem = `${path}: ${problemText(error)}`;
        return;
      }
      this.problem = problemText(error);
    }
    this.loading = false;
  }

  private ask(question: Omit<Question, 'answer'>): Promise<string | null> {
    this.reply(null);
    return new Promise((answer) => (this.question = { ...question, answer }));
  }
  private reply(value: string | null): void {
    const question = this.question;
    this.question = null;
    question?.answer(value);
  }

  // ---- a file shown

  private async show(entry: CardEntry): Promise<void> {
    this.hide();
    const shown: Shown = { entry, path: childPath(this.path, entry.name), stop: new AbortController() };
    this.shown = shown;
    const none = (why: string): Preview => ({ kind: 'none', name: entry.name, why });
    try {
      if (entry.size > PREVIEW_MAX) {
        shown.content = none(`Over ${sizeText(PREVIEW_MAX)}: download it to see it.`);
      } else {
        const { width, height } = this.channel.info;
        const { signal } = shown.stop;
        const head = await this.card.read(shown.path, 0, Math.min(entry.size, HEAD), signal);
        let content = previewOf(entry.name, head, width * height, entry.size <= HEAD);
        if (content.kind !== 'none' && entry.size > HEAD) {
          const rest = await this.card.download(shown.path, entry.size, { signal });
          content = previewOf(entry.name, new Uint8Array(await new Blob(rest).arrayBuffer()), width * height);
        }
        shown.content = content;
        if (content.kind === 'picture' && this.shown === shown) {
          shown.url = URL.createObjectURL(new Blob([content.bytes], { type: content.type }));
        }
      }
    } catch (error) {
      shown.content = none(`It cannot be read: ${problemText(error)}.`);
    }
    this.requestUpdate();
  }

  private hide(): void {
    this.shown?.stop.abort();
    if (this.shown?.url) URL.revokeObjectURL(this.shown.url);
    this.shown = null;
  }

  private choose(name: string, on: boolean): void {
    const chosen = new Set(this.chosen);
    if (on) chosen.add(name);
    else chosen.delete(name);
    this.chosen = chosen;
  }
  private get picked(): CardEntry[] {
    return this.entries.filter((entry) => this.chosen.has(entry.name));
  }

  /* One after the other; the first refusal stops them, and the folder is read again */
  private async each(what: string, names: readonly string[], work: (name: string) => Promise<unknown>): Promise<void> {
    this.problem = '';
    try {
      for (const name of names) {
        try {
          await work(name);
        } catch (error) {
          this.problem = `${what} ${name}: ${problemText(error)}`;
          break;
        }
      }
    } finally {
      this.status = '';
      await this.open(this.path);
    }
  }

  // ---- changes

  private async makeFolder(): Promise<void> {
    const folder = this.path;
    const name = await this.ask({ title: 'New folder', lines: [], action: 'Create', value: '', check: nameProblem });
    if (name !== null) await this.each('Create', [name], () => this.card.makeFolder(childPath(folder, name)));
  }

  private async rename(entry: CardEntry): Promise<void> {
    const folder = this.path;
    const name = await this.ask({ title: 'Rename', lines: [], action: 'Rename', value: entry.name, check: nameProblem });
    if (name === null || name === entry.name) return;
    await this.each('Rename', [entry.name], () => this.card.move(childPath(folder, entry.name), childPath(folder, name)));
  }

  private async moveHere(): Promise<void> {
    const { from, names } = this.moving!;
    const to = this.path;
    this.moving = null;
    await this.each('Move', names, (name) => this.card.move(childPath(from, name), childPath(to, name)));
  }

  private async delete(): Promise<void> {
    const folder = this.path;
    const picked = this.picked;
    const paths = picked.map((entry) => childPath(folder, entry.name));
    const total = { files: 0, folders: 0, bytes: 0 };
    const progress = (word: string, job: CardJob) => (this.status = `${word} ${job.path}: ${plural(job.files, 'file')}`);
    this.problem = '';
    try {
      for (const [index, entry] of picked.entries()) {
        const { files, folders, bytes } = entry.folder ? await this.card.count(paths[index], (job) => progress('Counting', job))
          : { files: 1, folders: 0, bytes: entry.size };
        total.files += files;
        total.folders += folders;
        total.bytes += bytes;
      }
    } catch (error) {
      this.problem = problemText(error);
      return;
    } finally {
      this.status = '';
    }
    const what = [total.folders ? plural(total.folders, 'folder') : '', total.files ? plural(total.files, 'file') : ''];
    const yes = await this.ask({
      title: 'Delete',
      lines: [picked.length === 1 ? picked[0].name : `${picked.length} items`,
        `${what.filter(Boolean).join(', ')}, ${sizeText(total.bytes)}. There is no way back.`, lossText(paths)],
      action: 'Delete',
    });
    if (yes === null) return;
    await this.each('Delete', picked.map((entry) => entry.name),
      (name) => this.card.remove(childPath(folder, name), (job) => progress('Deleting', job)));
  }

  /* The display's own files its firmware no longer uses: the user ticks those to delete */
  private async cleanUp(): Promise<void> {
    const ticked = new Set<string>();
    const answer = await this.ask({
      title: 'Clean up',
      lines: ['This firmware does not use these files. An older firmware could need them again.'],
      action: 'Delete',
      choices: this.idle.map(({ path, size }) => ({ value: path, name: useless(path).name, detail: `${sizeText(size)}, ${useless(path).why}` })),
      ticked,
    });
    if (answer !== null) await this.each('Delete', [...ticked], (path) => this.card.remove(path));
  }

  // ---- transfers, one at a time

  private async long(kind: Task['kind'], bytes: number): Promise<boolean> {
    if (bytes <= LARGE) return true;
    return await this.ask({
      title: kind === 'send' ? 'Send' : 'Download',
      lines: [`${sizeText(bytes)}: about ${durationText(seconds(bytes, this.speeds[kind]))}, at the speed of the display's Wi-Fi.`,
        'Keep this page open meanwhile.'],
      action: kind === 'send' ? 'Send' : 'Download',
    }) !== null;
  }

  private async send(files: File[]): Promise<void> {
    const folder = this.path;
    if (!files.length || isOwn(folder)) return;
    const bad = files.find((file) => nameProblem(file.name));
    if (bad) {
      this.problem = `${bad.name}: ${nameProblem(bad.name)}`;
      return;
    }
    if (!await this.long('send', files.reduce((sum, file) => sum + file.size, 0))) return;
    this.add(files.map((file) => ({ kind: 'send', name: file.name, path: childPath(folder, file.name), size: file.size, file })));
  }

  private async download(files: CardEntry[]): Promise<void> {
    const folder = this.path;
    if (!await this.long('get', files.reduce((sum, file) => sum + file.size, 0))) return;
    this.chosen = new Set();
    this.add(files.map(({ name, size }) => ({ kind: 'get', name, path: childPath(folder, name), size })));
  }

  private add(tasks: Pick<Task, 'kind' | 'name' | 'path' | 'size' | 'file'>[]): void {
    this.tasks = [...this.tasks, ...tasks.map((task): Task => (
      { ...task, done: 0, state: 'waiting', problem: '', replace: false, stop: new AbortController(), speed: 0 }))];
    void this.run();
  }

  private async run(): Promise<void> {
    if (this.running) return;
    this.running = true;
    for (let task; (task = this.tasks.find(({ state }) => state === 'waiting'));) await this.transfer(task);
    this.running = false;
  }

  private async transfer(task: Task): Promise<void> {
    task.state = 'running';
    this.requestUpdate();
    let first = -1;  // a file cut before goes on from there: not counted in the speed
    const started = performance.now();
    const progress = (done: number) => {
      if (first < 0) first = task.kind === 'send' ? done : 0;
      task.done = done;
      task.speed = (done - first) * 1000 / Math.max(1, performance.now() - started);
      this.requestUpdate();
    };
    const { signal } = task.stop;
    try {
      if (task.file) {
        const token = uploadToken(task.name, task.size, task.file.lastModified);
        await this.card.upload(task.path, task.file, token, task.replace, { progress, signal });
      } else {
        save(new Blob(await this.card.download(task.path, task.size, { progress, signal })), task.name);
      }
      if (task.size - first > 200 * 1024) this.speeds[task.kind] = task.speed;
      this.drop(task);
      if (task.kind === 'send' && this.isConnected) await this.open(this.path);
    } catch (error) {
      if (signal.aborted) {
        if (task.file) await this.forget(task);
        return;
      }
      task.state = error instanceof CardError && error.result === 'exists' ? 'exists' : 'failed';
      task.problem = problemText(error);
      this.requestUpdate();
    }
  }

  private drop(task: Task): void {
    this.tasks = this.tasks.filter((other) => other !== task);
  }
  private again(task: Task, replace = task.replace): void {
    Object.assign(task, { replace, state: 'waiting', problem: '', done: 0 });
    this.requestUpdate();
    void this.run();
  }
  /* Given up: what the card had received of it goes too */
  private cancel(task: Task): void {
    const before = task.state;
    task.stop.abort();
    this.drop(task);
    if (before === 'failed' && task.file) void this.forget(task);
  }
  private async forget(task: Task): Promise<void> {
    await this.card.cancelUpload(task.path, task.size, uploadToken(task.name, task.size, task.file!.lastModified))
      .catch(() => undefined);  // nothing was received yet, or the card went
  }

  private filesPicked(event: Event): void {
    const input = event.target as HTMLInputElement;
    void this.send([...input.files ?? []]);
    input.value = '';
  }

  private dragged(event: DragEvent): void {
    if (!event.dataTransfer?.types.includes('Files')) return;
    event.preventDefault();
    const taken = !isOwn(this.path);
    event.dataTransfer.dropEffect = taken ? 'copy' : 'none';
    this.dropping = taken;
  }
  private dropped(event: DragEvent): void {
    event.preventDefault();
    this.dropping = false;
    const items = [...event.dataTransfer?.items ?? []];
    if (items.some((item) => item.webkitGetAsEntry?.()?.isDirectory)) {
      this.problem = 'A folder cannot be sent: make it here, then send its files.';
      return;
    }
    void this.send([...event.dataTransfer?.files ?? []]);
  }

  // ---- drawing

  private header(key: SortKey, label: string) {
    const { order } = this;
    const on = order.key === key;
    return html`<th class=${key} aria-sort=${on ? (order.down ? 'descending' : 'ascending') : 'none'}><button
      @click=${() => (this.order = { key, down: on && !order.down })}>${label}${on ? (order.down ? ' ▼' : ' ▲') : ''}</button></th>`;
  }

  private row(entry: CardEntry) {
    const path = childPath(this.path, entry.name);
    const on = this.chosen.has(entry.name);
    const open = () => (entry.folder ? void this.open(path) : void this.show(entry));
    return html`<tr class=${on ? 'on' : ''}>
      <td class="pick"><input type="checkbox" .checked=${on} aria-label=${`Select ${entry.name}`}
        @change=${(e: Event) => this.choose(entry.name, (e.target as HTMLInputElement).checked)}></td>
      <td class="name"><button title=${entry.name} @click=${open}>${entry.folder ? FOLDER : FILE}<span>${entry.name}</span>
        ${entry.folder && this.path === '/' && isOwn(path) ? html`<i title="The display's own files">${icons.lock}</i>` : nothing}</button></td>
      <td class="size">${entry.folder ? '' : sizeText(entry.size)}</td>
      <td class="modified">${dateText(entry.modified)}</td></tr>`;
  }

  private toolbar(own: boolean) {
    if (this.moving) {
      const { from, names } = this.moving;
      return html`<div class="bar"><span>Move ${names.length === 1 ? names[0] : `${names.length} items`}: open the folder to put
        ${names.length === 1 ? 'it' : 'them'} in</span>
        <button class="btn on" ?disabled=${!canMove(from, names, this.path)} @click=${this.moveHere}>${icons.check}Move here</button>
        <button class="btn" @click=${() => (this.moving = null)}>${icons.close}Cancel</button></div>`;
    }
    const picked = this.picked;
    if (!picked.length) {
      return html`<div class="bar">
        <label class="btn ${own ? 'off' : ''}" title="Send files to this folder; they can be dropped on the page too">${icons.export}Send
          <input type="file" multiple ?disabled=${own} @change=${this.filesPicked}></label>
        <button class="btn" ?disabled=${own} @click=${this.makeFolder}>${FOLDER}New folder</button>
        <button class="btn" title="Read the folder again" aria-label="Refresh" @click=${() => { this.problem = ''; void this.open(this.path); }}>${icons.restart}</button>
        ${this.idle.length ? html`<button class="btn" title="Files of the display that its firmware no longer uses"
          @click=${this.cleanUp}>${icons.clear}Clean up (${this.idle.length})</button>` : nothing}
      </div>`;
    }
    const folders = picked.some((entry) => entry.folder);
    const locked = own || (this.path === '/' && picked.some((entry) => isOwn(`/${entry.name}`)));
    return html`<div class="bar">
      <button class="btn" ?disabled=${folders} title=${folders ? 'Files only: open the folder to download its files' : ''}
        @click=${() => this.download(picked)}>${icons.import}Download</button>
      <button class="btn" ?disabled=${locked || picked.length !== 1} @click=${() => this.rename(picked[0])}>${icons.pencil}Rename</button>
      <button class="btn" ?disabled=${locked} @click=${() => {
        this.moving = { from: this.path, names: picked.map((entry) => entry.name) };
        this.chosen = new Set();
      }}>${icons.swap}Move</button>
      <button class="btn" ?disabled=${(locked && folders) || this.status !== ''} @click=${this.delete}>${icons.trash}Delete</button>
      <button class="btn" @click=${() => (this.chosen = new Set())}>${icons.close}${picked.length} selected</button></div>`;
  }

  private transferRow(task: Task) {
    const left = seconds(task.size - task.done, task.speed);
    const text = {
      waiting: 'waiting',
      running: `${sizeText(task.done)} of ${sizeText(task.size)}${task.speed && left ? `, ${durationText(left)} left` : ''}`,
      exists: 'this name is already on the card',
      failed: task.problem,
    }[task.state];
    return html`<li class=${task.state}>
      <span class="what">${task.kind === 'send' ? icons.export : icons.import}<b>${task.name}</b></span>
      <span class="how" role=${task.state === 'failed' ? 'alert' : nothing}>${text}</span>
      ${task.state === 'exists' ? html`<button class="btn" @click=${() => this.again(task, true)}>Replace</button>` : nothing}
      ${task.state === 'failed' ? html`<button class="btn" @click=${() => this.again(task)}>Try again</button>` : nothing}
      <button class="btn" @click=${() => this.cancel(task)}>${task.state === 'exists' ? 'Skip' : 'Cancel'}</button>
      <progress max=${task.size || 1} .value=${task.done} aria-label=${task.name}></progress></li>`;
  }

  private preview({ entry, content, url }: Shown) {
    const damaged = () => {
      this.shown = { ...this.shown!, content: { kind: 'none', name: entry.name, why: 'This file is damaged: it cannot be shown.' } };
    };
    // A small picture keeps its pixels
    const loaded = ({ target }: Event) => {
      const image = target as HTMLImageElement;
      image.classList.toggle('pixels', image.naturalWidth <= 256);
    };
    const { width, height } = this.channel.info;
    const body = !content ? html`<p class="dim">loading...</p>`
      : content.kind === 'none' ? html`<p>${content.why}</p>`
      : content.kind === 'text' ? html`<pre tabindex="0">${content.text || 'This file is empty.'}</pre>`
      : content.kind === 'drawing' ? html`<canvas class="pixels" width=${width} height=${height}></canvas>`
      : html`<img alt=${content.name} src=${url ?? ''} @load=${loaded} @error=${damaged}>`;
    return html`<dialog class="panel wide" aria-label=${entry.name} @cancel=${(e: Event) => { e.preventDefault(); this.hide(); }}>
      <span class="title">${content?.name ?? entry.name}</span>
      ${body}
      <p class="dim">${entry.name}, ${sizeText(entry.size)}${entry.modified ? `, ${dateText(entry.modified)}` : ''}</p>
      <div class="bar"><button class="btn on" autofocus @click=${() => this.hide()}>Close</button>
        <button class="btn" @click=${() => { this.hide(); void this.download([entry]); }}>${icons.import}Download</button></div>
    </dialog>`;
  }

  private dialog({ title, lines, action, value, check, choices, ticked }: Question) {
    const tick = (path: string, on: boolean) => {
      if (on) ticked!.add(path);
      else ticked!.delete(path);
      this.requestUpdate();
    };
    const submit = (event: Event) => {
      event.preventDefault();
      const field = (event.target as HTMLFormElement).querySelector<HTMLInputElement>('.text');
      const text = field?.value.trim() ?? '';
      const problem = field ? check?.(text) ?? '' : '';
      field?.setCustomValidity(problem);
      if (problem) field!.reportValidity();
      else this.reply(text);
    };
    return html`<dialog class="panel" aria-label=${title} @cancel=${(e: Event) => { e.preventDefault(); this.reply(null); }}>
      <span class="title">${title}</span>
      <form novalidate @submit=${submit}>
        ${lines.filter(Boolean).map((line) => html`<p>${line}</p>`)}
        ${choices ? html`<div class="choices">${choices.map((choice) => html`<label><input type="checkbox" .checked=${ticked!.has(choice.value)}
          @change=${(e: Event) => tick(choice.value, (e.target as HTMLInputElement).checked)}><span><b>${choice.name}</b><br>${choice.detail}</span></label>`)}</div>` : nothing}
        ${value === undefined ? nothing : html`<input class="text" .value=${value} aria-label="Name" maxlength="200" spellcheck="false"
          @input=${(e: Event) => (e.target as HTMLInputElement).setCustomValidity('')}>`}
        <div class="bar"><button class="btn on" ?disabled=${ticked?.size === 0}>${action}</button>
          <button class="btn" type="button" ?autofocus=${value === undefined} @click=${() => this.reply(null)}>Cancel</button></div>
      </form></dialog>`;
  }

  render() {
    const own = isOwn(this.path);
    const shown = sorted(this.entries, this.order.key, this.order.down);
    const all = shown.length > 0 && shown.every((entry) => this.chosen.has(entry.name));
    return html`<div class="panel ${this.dropping ? 'dropping' : ''}" @dragover=${this.dragged} @drop=${this.dropped}
        @dragleave=${() => (this.dropping = false)}>
      <span class="title">Memory card</span>
      <div class="top"><nav aria-label="Folder">${crumbs(this.path).map(({ name, path }, index) => html`${index ? html`<span>/</span>` : nothing}<button
        aria-current=${path === this.path ? 'page' : nothing} @click=${() => this.open(path)}>${name}</button>`)}</nav>
        ${this.free ? html`<span class="free">${sizeText(this.free)} free</span>` : nothing}</div>
      ${this.toolbar(own)}
      ${own ? html`<p class="dim">The display's own files: they can be downloaded and deleted, nothing else.</p>` : nothing}
      ${this.problem ? html`<p class="problem" role="alert">${this.problem}</p>` : nothing}
      ${this.status ? html`<p class="dim" role="status">${this.status}
        <button class="btn" @click=${() => void this.card.stop().catch(() => undefined)}>Stop</button></p>` : nothing}
      ${this.tasks.length ? html`<ul aria-label="Transfers">${this.tasks.map((task) => this.transferRow(task))}</ul>` : nothing}
      ${shown.length ? html`<table><thead><tr><th class="pick"><input type="checkbox" aria-label="Select all" .checked=${all}
          @change=${() => (this.chosen = new Set(all ? [] : shown.map((entry) => entry.name)))}></th>
          ${this.header('name', 'Name')}${this.header('size', 'Size')}${this.header('modified', 'Modified')}</tr></thead>
        <tbody>${shown.map((entry) => this.row(entry))}</tbody></table>`
        : html`<p class="dim">${this.loading ? 'loading...' : this.problem ? '' : 'This folder is empty.'}</p>`}
    </div>${this.question ? this.dialog(this.question) : this.shown ? this.preview(this.shown) : nothing}`;
  }

  static styles = [theme, css`
    :host { display: block; padding: 24px 16px; }
    .panel { max-width: 900px; margin: 0 auto; padding: 20px 14px 14px; }
    .panel.dropping { border-color: var(--on); }
    .top { display: flex; align-items: baseline; gap: 12px; margin-bottom: 12px; }
    nav { flex: 1; min-width: 0; overflow-wrap: anywhere; }
    nav button, th button, td button { background: none; border: 0; padding: 4px; cursor: pointer; text-align: left; }
    nav button { overflow-wrap: anywhere; color: var(--accent); }
    nav button[aria-current] { color: var(--ink); cursor: default; }
    nav span, .dim, .free { color: var(--dim); font-weight: 400; }
    .free { white-space: nowrap; }
    .bar { display: flex; flex-wrap: wrap; align-items: center; gap: 6px; margin-bottom: 12px; }
    .bar .btn { min-height: 34px; font-size: 11px; }
    .off { opacity: 0.45; pointer-events: none; }
    input[type=file] { position: absolute; width: 1px; height: 1px; opacity: 0; }
    label.btn { position: relative; }
    label.btn:focus-within, button:focus-visible { outline: 2px solid var(--on); outline-offset: 1px; }
    p { margin: 0 0 12px; }
    .problem { color: var(--warn); }
    table { width: 100%; border-collapse: collapse; table-layout: fixed; }
    th { text-align: left; font-size: 11px; color: var(--dim); text-transform: uppercase; border-bottom: 3px solid var(--dark); }
    td { border-bottom: 1px solid var(--dash); font-weight: 400; }
    tr.on td { background: var(--field); }
    tbody tr:hover td { background: var(--field); }
    .pick { width: 34px; text-align: center; }
    .pick input { width: 18px; height: 18px; margin: 0; vertical-align: middle; accent-color: var(--on); }
    .size { width: 84px; }
    td.size, td.modified { color: var(--dim); white-space: nowrap; }
    .modified { width: 150px; }
    td.name button { display: flex; align-items: center; gap: 8px; width: 100%; min-height: 38px; }
    td.name span { overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
    td.name svg { width: 20px; height: 20px; color: var(--accent); }
    td.name i svg { width: 14px; height: 14px; color: var(--dim); }
    ul { list-style: none; margin: 0 0 14px; padding: 0; display: grid; gap: 6px; }
    li { display: flex; flex-wrap: wrap; align-items: center; gap: 6px 10px; padding: 8px; background: var(--field); }
    li .btn { font-size: 11px; }
    .what { display: flex; align-items: center; gap: 6px; min-width: 0; flex: 1 1 140px; }
    .what b { overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
    .how { color: var(--dim); font-weight: 400; }
    .failed .how, .exists .how { color: var(--warn); }
    progress { flex-basis: 100%; width: 100%; height: 8px; accent-color: var(--on); }
    dialog { color: inherit; width: min(440px, calc(100vw - 32px)); overflow: visible; }
    dialog::backdrop { background: #000a; }
    dialog p { font-weight: 400; overflow-wrap: anywhere; }
    .choices { max-height: 50vh; overflow: auto; margin-bottom: 12px; }
    .choices label { display: flex; align-items: flex-start; gap: 10px; padding: 8px 0; font-weight: 400; cursor: pointer; overflow-wrap: anywhere; }
    .choices input { flex: none; width: 18px; height: 18px; margin: 0; accent-color: var(--on); }
    dialog .text { width: 100%; margin-bottom: 12px; padding: 8px; background: var(--field); border: 3px solid var(--dark); }
    dialog .bar { margin: 0; }
    dialog.wide { width: min(860px, calc(100vw - 32px)); }
    .wide .title { max-width: calc(100% - 20px); overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
    .wide img, canvas { display: block; max-width: 100%; max-height: 62vh; margin: 0 auto 12px; background: #000; }
    .wide .pixels { width: 100%; object-fit: contain; image-rendering: pixelated; }
    pre { max-height: 62vh; margin: 0 0 12px; padding: 8px; overflow: auto; background: var(--field); font: inherit;
      font-weight: 400; white-space: pre-wrap; overflow-wrap: anywhere; }
    @media (max-width: 600px) {
      :host { padding: 16px 8px; }
      .panel { padding: 18px 8px 10px; }
      .modified { display: none; }
      dialog .text { font-size: 16px; }
    }
  `];
}

const FOLDER = html`<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linejoin="round"
  aria-hidden="true"><path d="M3.5 19V5.5h6l2 2.5h9v11z"/></svg>`;
const FILE = html`<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linejoin="round"
  aria-hidden="true"><path d="M6 3.5h8l4.5 4.5v12.5H6z"/><path d="M14 3.5V8h4.5"/></svg>`;

function draw(canvas: HTMLCanvasElement, rgb: Uint8Array): void {
  const context = canvas.getContext('2d')!;
  const image = context.createImageData(canvas.width, canvas.height);
  for (let from = 0, to = 0; from < rgb.length; from += 3, to += 4) image.data.set([rgb[from], rgb[from + 1], rgb[from + 2], 255], to);
  context.putImageData(image, 0, 0);
}

/* To the browser's downloads */
function save(blob: Blob, name: string): void {
  const link = document.createElement('a');
  link.href = URL.createObjectURL(blob);
  link.download = name;
  link.click();
  setTimeout(() => URL.revokeObjectURL(link.href), 60000);
}

customElements.define('zs-files', FilesView);

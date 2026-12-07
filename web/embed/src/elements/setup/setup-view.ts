/* The Setup tab (setup/client.ts): the extensions' setup assistants. Without a session, a card per procedure: where its
   result comes from, start, reset, and the calibration: line to keep it in the hardware YAML. During a session, its
   step: the instruction (the display shows it too), the live values, the step's buttons and sliders, then cancel and
   next (apply after the last step), next only once the step's condition is met. Everything is drawn from the
   procedures' descriptions: no code of its own for each extension. */
import { LitElement, css, html, nothing } from 'lit';

import type { Channel } from '../../channel';
import { SetupClient, calibrationLine, type SetupControl, type SetupProcedure } from '../../setup/client';
import { theme } from '../../style';

const SLIDER_MS = 150;  // a slider sends at most this often, then its last value

export class SetupView extends LitElement {
  static properties = {
    channel: { attribute: false },
    sliders: { state: true },
  };

  declare channel: Channel;
  /* The sliders' values as moved here, by key, until the session's step changes */
  declare sliders: Record<string, number>;
  private client?: SetupClient;
  private stop?: () => void;
  private sliderTimers = new Map<string, number>();
  private pendingSliders = new Map<string, number>();
  private shownStep = '';

  constructor() {
    super();
    this.sliders = {};
  }

  connectedCallback(): void {
    super.connectedCallback();
    this.client ??= new SetupClient(this.channel);
    this.stop = this.client.onChange(() => this.requestUpdate());
  }

  disconnectedCallback(): void {
    super.disconnectedCallback();
    this.stop?.();
  }

  private slide(key: string, value: number): void {
    this.sliders = { ...this.sliders, [key]: value };
    this.pendingSliders.set(key, value);
    if (this.sliderTimers.has(key)) return;
    this.client!.command(key, String(value));
    this.pendingSliders.delete(key);
    this.sliderTimers.set(key, window.setTimeout(() => {
      this.sliderTimers.delete(key);
      const pending = this.pendingSliders.get(key);
      if (pending !== undefined) this.slide(key, pending);
    }, SLIDER_MS));
  }

  private control(control: SetupControl) {
    const client = this.client!;
    if (control.kind === 'button')
      return html`<button class="btn" @click=${() => client.command(control.key, 'press')}>${control.label}</button>`;
    // As moved here, else the step's live value of the same key (where it is now), else its minimum
    const live = Number(this.client!.state?.live[control.key]);
    const value = this.sliders[control.key] ?? (Number.isFinite(live) ? live : control.min);
    return html`<label class="row"><span class="label">${control.label}</span>
      <input type="range" min=${control.min} max=${control.max} step=${control.step} .value=${String(value)}
        @input=${(e: Event) => this.slide(control.key, Number((e.target as HTMLInputElement).value))}>
      <span class="value">${value}</span></label>`;
  }

  private session(procedure: SetupProcedure) {
    const client = this.client!, state = client.state!;
    const index = Math.min(state.step, procedure.steps.length - 1);
    const step = procedure.steps[index];
    const key = `${procedure.extension}:${index}`;
    if (key !== this.shownStep) {  // a new step: its sliders start again
      this.shownStep = key;
      this.sliders = {};
    }
    const last = index === procedure.steps.length - 1;
    return html`<section class="panel session">
      <span class="title">${procedure.title}, step ${index + 1} / ${procedure.steps.length}</span>
      <p class="instruction">${step.instruction}</p>
      ${step.values.length ? html`<dl class="live">${step.values.map((v) => html`<dt>${v.label}</dt>
        <dd>${state.live[v.key] ?? '-'}${v.unit ? ` ${v.unit}` : ''}</dd>`)}</dl>` : nothing}
      ${step.controls.length ? html`<div class="controls">${step.controls.map((c) => this.control(c))}</div>` : nothing}
      <div class="actions">
        <button class="btn" @click=${() => client.cancel()}>Cancel</button>
        <span class="hint">${state.ready ? '' : 'waiting for the step\'s condition'}</span>
        <button class="btn on" ?disabled=${!state.ready} @click=${() => client.next()}>${
          !last ? 'Next' : procedure.results.length ? 'Apply' : 'Done'}</button>
      </div>
    </section>`;
  }

  private card(procedure: SetupProcedure, busy: boolean) {
    const client = this.client!, state = client.state!;
    // A check (no result: the clock's) keeps nothing: neither its state nor a reset
    const check = !procedure.results.length;
    const where = check ? 'a check, nothing kept' : state.states[procedure.extension] ?? '?';
    const line = calibrationLine(state.defaults[procedure.extension] ?? {});
    return html`<section class="panel card">
      <span class="title">${procedure.title}</span>
      <p class="where">${procedure.extension}: ${where}</p>
      ${line ? html`<p class="dim">To keep it after an erase of the flash, in the binding of the hardware YAML:</p>
        <code>${line}</code>` : nothing}
      <div class="actions">
        ${check ? html`<span></span>` : html`<button class="btn" ?disabled=${busy || !where.startsWith('set')}
          @click=${() => client.reset(procedure.extension)}>Reset</button>`}
        <span class="hint"></span>
        <button class="btn on" ?disabled=${busy} @click=${() => client.begin(procedure.extension)}>Start</button>
      </div>
    </section>`;
  }

  render() {
    const client = this.client!;
    const state = client.state;
    if (!state) return html`<p class="wait">waiting for the display...</p>`;
    const running = state.extension ? client.procedure() : undefined;
    return html`<div class="setup">
      ${running ? this.session(running) : nothing}
      ${client.procedures.map((p) => this.card(p, !!state.extension))}
      ${client.procedures.length ? nothing : html`<p class="wait">no setup assistant on this display</p>`}
    </div>`;
  }

  static styles = [theme, css`
    :host { display: block; height: 100%; overflow: auto; }
    .wait { padding: 24px; color: var(--dim); font-weight: 400; }
    .setup { max-width: 560px; margin: 0 auto; padding: 26px 16px 30px; display: grid; gap: 22px; }
    .panel { padding: 20px 14px 14px; }
    p { margin: 0 0 10px; font-weight: 400; }
    .instruction { font-weight: 700; font-size: 15px; }
    .dim, .hint { color: var(--dim); font-size: 12px; }
    code { display: block; margin: 0 0 10px; padding: 6px 8px; background: var(--field); border: 3px solid var(--dark);
      font-weight: 400; overflow-wrap: anywhere; }
    dl.live { display: grid; grid-template-columns: auto 1fr; gap: 6px 14px; margin: 0 0 12px; }
    dt { color: var(--dim); font-size: 11px; text-transform: uppercase; }
    dd { margin: 0; text-align: right; }
    .controls { display: grid; gap: 10px; margin-bottom: 14px; justify-items: start; }
    .row { display: flex; align-items: center; gap: 10px; width: 100%; }
    .label { min-width: 80px; }
    .value { min-width: 48px; text-align: right; }
    input[type=range] { flex: 1; accent-color: var(--on); }
    .actions { display: flex; align-items: center; gap: 10px; }
    .actions .hint { flex: 1; text-align: center; }
  `];
}

customElements.define('zs-setup', SetupView);

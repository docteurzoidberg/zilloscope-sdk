/* What the simulated device publishes while the page loads the mirror module of a new description (a restart, an
   update): the module takes a moment to load, and the events of that moment would go to the mirror of before, or to
   none. They are kept here, then given to the new mirror once it is loaded, after the description's own values; a
   load overtaken by a newer description is dropped. */
import type { ClockShift, LabDefinition } from '../shared/messages.js';

/* The part of the mirror (common/mirror.ts) it feeds */
export interface MirrorTarget {
  input(key: string, value: string): void;
  lab(kind: string, name: string, type: string, params: Record<string, string>): boolean;
  setClock(clock: ClockShift): void;
  setState(state: string, text?: string, receivedAt?: number): void;
  setText(text: string): void;
}

export class PendingEvents {
  private generation = 0;
  private state?: { value: string; at: number };
  private text?: string;
  private inputs = new Map<string, string>();
  private clock?: ClockShift;
  private labs: LabDefinition[] = [];

  /* A new description: what came before it no longer counts. Its number, to give to applyTo */
  begin(): number {
    this.state = this.text = this.clock = undefined;
    this.inputs.clear();
    this.labs = [];
    return ++this.generation;
  }

  /* No newer description came since `generation` began */
  isCurrent(generation: number): boolean {
    return generation === this.generation;
  }

  display(state: string, at = Date.now()): void {
    this.state = { value: state, at };
  }

  notification(text: string): void {
    this.text = text;
  }

  input(key: string, value: string): void {
    this.inputs.set(key, value);
  }

  setClock(clock: ClockShift): void {
    this.clock = clock;
  }

  lab(definition: LabDefinition): void {
    this.labs.push(definition);
  }

  /* Gives the mirror loaded for description `generation` what came since it, over the description's state and text;
     false (nothing given) if a newer description came meanwhile */
  applyTo(mirror: MirrorTarget, generation: number, described: { state: string; text: string }): boolean {
    if (generation !== this.generation) return false;
    for (const [key, value] of this.inputs) mirror.input(key, value);
    for (const d of this.labs) mirror.lab(d.kind, d.name, d.type, d.params);
    if (this.clock) mirror.setClock(this.clock);
    if (this.state) mirror.setState(this.state.value, this.text ?? described.text, this.state.at);
    else mirror.setState(described.state, this.text ?? described.text);
    return true;
  }
}

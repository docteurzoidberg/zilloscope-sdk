/* What the simulated device publishes (sim.cpp, zs_events), as the server reads it. */

/* zs_events's text: "key=value" lines, a value's backslashes and line breaks escaped (sim.cpp, event_value) */
export function parseEvents(text: string): Array<[string, string]> {
  return text.split('\n').filter(Boolean).map((line) => {
    const eq = line.indexOf('=');
    const value = line.slice(eq + 1).replace(/\\(.)/g, (_, c: string) => (c === 'n' ? '\n' : c === 'r' ? '\r' : c));
    return [line.slice(0, eq), value];
  });
}

/* A line of the display's logs, as ESPHome's web_server sends it in a `log` event (/events):
   "<colour>[L][tag:line]: message<reset>", the colour that of its level, "[L][tag:line][task]: ..." when it comes from
   another task than the main loop; a message can hold several lines. */
export interface LogLine {
  level: string;  // e w i c d v; '' for a marker of the page
  tag: string;  // the component and line, then the task in brackets when there is one
  text: string;
}

const ANSI = /\x1b\[[0-9;]*m/g;
const LINE = /^\[([EWICDV])\]\[([^\]]*)\](?:\[([^\]]*)\])?:? ?([\s\S]*)$/;

/* One `log` event: its level, tag and text, or null when it is not a log line */
export function parseLog(data: string): LogLine | null {
  const match = LINE.exec(data.replace(ANSI, '').replace(/\s+$/, ''));
  if (!match) return null;
  return { level: match[1].toLowerCase(), tag: match[3] ? `${match[2]} [${match[3]}]` : match[2], text: match[4] };
}

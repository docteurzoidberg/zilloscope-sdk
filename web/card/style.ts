/* The card's look: the enclosure, the screen, the messages, the controls and the test bench */
export const STYLE = `
  :host { display: block; }
  ha-card { overflow: hidden; }
  .frame { padding: 4.5%; border-radius: 12px; background: var(--zs-frame, #5a6236);
    background-image: linear-gradient(160deg, rgba(255,255,255,0.14), rgba(0,0,0,0) 55%, rgba(0,0,0,0.18));
    box-shadow: inset 0 2px 0 rgba(255,255,255,0.18), inset 0 -3px 0 rgba(0,0,0,0.35); }
  .frame.bare { padding: 0; background: none; box-shadow: none; }
  .bezel { position: relative; background: #050505; border-radius: 8px; padding: 1.2%;
    box-shadow: inset 0 0 0 2px #2b2e20; }
  .blind { position: absolute; inset: 0; display: flex; flex-direction: column; align-items: center;
    justify-content: center; gap: 4px; color: #a9b27a; letter-spacing: 0.2em; text-transform: uppercase;
    font-family: ui-monospace, 'Cascadia Mono', Consolas, monospace; font-size: 14px; }
  .blind small { letter-spacing: 0.05em; text-transform: none; font-size: 11px; color: #8d936e; }
  .blind[hidden] { display: none; }
  .frame.bare .bezel { border-radius: 0; padding: 0; box-shadow: none; }
  canvas { display: block; width: 100%; height: auto; border-radius: 3px; }
  canvas.empty { aspect-ratio: 3 / 1; }
  .message { padding: 10px 16px; color: var(--secondary-text-color); font-size: 13px; }
  .message[hidden] { display: none; }
  .controls { padding: 10px 12px 12px; display: grid; gap: 8px;
    font-family: ui-monospace, 'Cascadia Mono', Consolas, monospace; font-size: 12px; }
  .controls[hidden] { display: none; }
  .label { color: #a9b27a; letter-spacing: 0.15em; text-transform: uppercase; font-size: 10px; margin-bottom: 4px; }
  .row { display: flex; flex-wrap: wrap; gap: 5px; align-items: center; }
  button, select, input { font: inherit; color: #d8dcc0; background: #2a2e1d; border: 1px solid #454b30;
    border-radius: 6px; padding: 4px 8px; }
  button { cursor: pointer; }
  button:hover { border-color: #7b8550; }
  button.on { background: #5a6236; border-color: #a9b27a; color: #f2f4e4; }
  input[type=text] { flex: 1; min-width: 120px; }
  input[type=number] { width: 56px; }
  label { display: inline-flex; gap: 4px; align-items: center; color: #b9bd9f; }
  .status { color: #8d936e; font-size: 11px; }
  .bench { padding: 0 12px 12px; font-family: ui-monospace, 'Cascadia Mono', Consolas, monospace; font-size: 12px; }
  .bench[hidden] { display: none; }
  .bench summary { cursor: pointer; color: #a9b27a; letter-spacing: 0.15em; text-transform: uppercase; font-size: 10px; }
  .lab { display: grid; gap: 6px; margin-top: 8px; }
  .lab-how, .muted { color: #8d936e; font-size: 11px; }
  .lab-problem { color: #e0a040; font-size: 11px; }
`;

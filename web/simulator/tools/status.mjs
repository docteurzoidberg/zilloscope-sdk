// One status message of a running simulator instance (its page WebSocket), as one line of JSON ({} when it does
// not answer within 3 s). Run by tools/simulator.py status.
// Usage: node web/simulator/tools/status.mjs <page port>
import WebSocket from 'ws';

const [port] = process.argv.slice(2);
const socket = new WebSocket(`ws://127.0.0.1:${port}/ws`);
const timer = setTimeout(() => { console.log('{}'); process.exit(1); }, 3000);
socket.on('message', (data, binary) => {
  if (binary) return;
  const message = JSON.parse(String(data));
  if (message.t !== 'status') return;
  clearTimeout(timer);
  console.log(JSON.stringify(message.status));
  socket.close();
  process.exit(0);
});
socket.on('error', () => { console.log('{}'); process.exit(1); });

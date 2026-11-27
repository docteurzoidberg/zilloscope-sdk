// One status message of a running simulator instance (its page WebSocket), as one line of JSON.
// Usage: node status.mjs <page port> <repository root>
import { createRequire } from 'node:module';
import { join } from 'node:path';

const [port, root] = process.argv.slice(2);
const WebSocket = createRequire(join(root, 'web/package.json'))('ws');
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

/* Runs a Python tool of the repository with the interpreter of ZS_PYTHON (see local-env.ts), for the npm scripts:
   neither bash nor the name python3 is needed, so they run the same on Linux, macOS and Windows.

   tsx simulator/tools/python.ts ../tools/build_wasm.py [arguments...] */
import { spawnSync } from 'node:child_process';
import { python } from './local-env.js';

const [script, ...args] = process.argv.slice(2);
if (!script) {
  console.error('usage: tsx simulator/tools/python.ts <script.py> [arguments...]');
  process.exit(2);
}
const result = spawnSync(python(), [script, ...args], { stdio: 'inherit' });
if (result.error) {
  console.error(`${python()}: ${result.error.message} (set ZS_PYTHON in .env, see .env.example)`);
  process.exit(1);
}
process.exit(result.status ?? 1);

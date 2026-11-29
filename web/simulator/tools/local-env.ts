/* Settings of the local installation for the Node tools, read as tools/zstool/env.py reads them: the environment,
   then .env at the repository's root (not in git), then .env.example, the first that gives a value. An empty value
   counts as not set; quotes around the whole value are dropped; the last line of a file wins. */
import { existsSync, readFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

export const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), '../../..');

function readFile(file: string): Map<string, string> {
  const values = new Map<string, string>();
  if (!existsSync(file)) return values;
  for (const raw of readFileSync(file, 'utf8').split(/\r?\n/)) {
    const line = raw.trim();
    if (!line || line.startsWith('#') || !line.includes('=')) continue;
    const at = line.indexOf('=');
    let value = line.slice(at + 1).trim();
    if (value.length >= 2 && value[0] === value.at(-1) && (value[0] === '"' || value[0] === "'")) {
      value = value.slice(1, -1);
    }
    values.set(line.slice(0, at).trim(), value);
  }
  return values;
}

/** The value of key: from the environment, else .env, else .env.example, else fallback. */
export function localEnv(key: string, fallback?: string): string | undefined {
  if (process.env[key]) return process.env[key];
  for (const name of ['.env', '.env.example']) {
    const value = readFile(join(ROOT, name)).get(key);
    if (value) return value;
  }
  return fallback;
}

/** The Python interpreter of the tools: ZS_PYTHON, else python3 (python on Windows, where python3 is often missing
    or the Store's alias). */
export function python(): string {
  return localEnv('ZS_PYTHON', process.platform === 'win32' ? 'python' : 'python3')!;
}

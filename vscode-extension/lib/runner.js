'use strict';
// Логіка запуску аналізатора і розбору виводу. Не залежить від API VS Code,
// тому її можна тестувати звичайним node.

const { execFile } = require('child_process');
const os = require('os');
const path = require('path');

/** Підставляє ${workspaceFolder}, ${fileDirname}, ${env:NAME} і ~ . */
function expandVars(value, vars) {
  if (typeof value !== 'string') return value;
  let out = value
    .replace(/\$\{workspaceFolder\}/g, vars.workspaceFolder || '')
    .replace(/\$\{fileDirname\}/g, vars.fileDirname || '')
    .replace(/\$\{env:([^}]+)\}/g, (_, n) => process.env[n] || '');
  if (out === '~' || out.startsWith('~/')) out = path.join(os.homedir(), out.slice(1));
  return out;
}

/** Будує аргументи командного рядка для analyzer. */
function buildArgs(filePath, cfg) {
  const args = ['--format=json'];
  if (cfg.rules && cfg.rules.trim()) args.push(`--rules=${cfg.rules.trim()}`);
  if (cfg.compileCommandsDir) {
    args.push('-p', cfg.compileCommandsDir, filePath);
  } else {
    args.push(filePath, '--', ...(cfg.compilerArgs || []));
  }
  return args;
}

const CLANG_DIAG_RE = /^(.*?):(\d+):(\d+):\s+(fatal error|error|warning|note):\s+(.*)$/;

/** Розбирає stderr Clang (помилки компіляції) у список діагностик. */
function parseCompilerErrors(stderr) {
  const result = [];
  for (const line of stderr.split(/\r?\n/)) {
    const m = CLANG_DIAG_RE.exec(line);
    if (!m) continue;
    const kind = m[4];
    if (kind === 'note' || kind === 'warning') continue;
    const ln = Number(m[2]);
    const col = Number(m[3]);
    result.push({
      file: m[1],
      severity: 'error',
      source: 'clang',
      message: m[5],
      rule: null,
      range: { start: { line: ln, column: col }, end: { line: ln, column: col + 1 } },
    });
  }
  return result;
}

/** Розбирає JSON-вивід аналізатора. Повертає масив діагностик. */
function parseAnalyzerOutput(stdout) {
  const start = stdout.indexOf('[');
  const end = stdout.lastIndexOf(']');
  if (start < 0 || end < start) return [];
  const data = JSON.parse(stdout.slice(start, end + 1));
  return data.map((d) => ({ ...d, source: 'VMA' }));
}

/**
 * Запускає analyzer для одного файлу.
 * Повертає Promise<{ diagnostics, stderr, exitCode }>, або кидає помилку
 * з code === 'ENOENT', якщо бінарник не знайдено.
 */
function runAnalyzer(exe, filePath, cfg, opts = {}) {
  const args = buildArgs(filePath, cfg);
  return new Promise((resolve, reject) => {
    const child = execFile(
      exe,
      args,
      {
        cwd: opts.cwd || path.dirname(filePath),
        timeout: (cfg.timeoutSeconds || 30) * 1000,
        maxBuffer: 32 * 1024 * 1024,
        env: { ...process.env, NO_COLOR: '1' },
      },
      (err, stdout, stderr) => {
        if (err && (err.code === 'ENOENT' || err.code === 'EACCES')) return reject(err);
        if (err && err.killed) return reject(Object.assign(new Error('timeout'), { code: 'TIMEOUT' }));
        // 0 = все добре, 1 = є попередження, 2 = помилка компіляції / опцій
        const exitCode = err ? (typeof err.code === 'number' ? err.code : 2) : 0;
        let diagnostics;
        try {
          diagnostics = parseAnalyzerOutput(stdout);
        } catch (e) {
          return reject(Object.assign(new Error(`Cannot parse analyzer output: ${e.message}\n${stdout}`), { code: 'PARSE' }));
        }
        if (cfg.showCompilerErrors !== false) diagnostics = diagnostics.concat(parseCompilerErrors(stderr));
        resolve({ diagnostics, stderr, exitCode, args });
      }
    );
    if (opts.onSpawn) opts.onSpawn(child);
  });
}

/** Перетворює колонку в байтах UTF-8 (як дає Clang) на індекс символу JS (UTF-16). */
function byteColumnToCharIndex(lineText, byteColumn1Based) {
  const bytes = Math.max(0, byteColumn1Based - 1);
  const buf = Buffer.from(lineText, 'utf8');
  if (bytes >= buf.length) return lineText.length;
  return buf.subarray(0, bytes).toString('utf8').length;
}

module.exports = { expandVars, buildArgs, parseAnalyzerOutput, parseCompilerErrors, runAnalyzer, byteColumnToCharIndex };

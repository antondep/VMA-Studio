'use strict';

const fs = require('fs');
const path = require('path');
const crypto = require('crypto');
const { execFile } = require('child_process');

const MAX_LEVELS = 12;

const isFile = (p) => { try { return fs.statSync(p).isFile(); } catch { return false; } };
const isDir = (p) => { try { return fs.statSync(p).isDirectory(); } catch { return false; } };

function ancestors(fileDir, rootDir) {
  const out = [];
  let dir = path.resolve(fileDir);
  const root = rootDir ? path.resolve(rootDir) : null;
  for (let i = 0; i < MAX_LEVELS; i++) {
    out.push(dir);
    if (root && dir === root) break;
    const parent = path.dirname(dir);
    if (parent === dir) break;
    dir = parent;
  }
  return out;
}

function candidateDbDirs(dir) {
  const c = [dir, path.join(dir, 'build'), path.join(dir, 'out'), path.join(dir, 'builddir')];
  try {
    for (const e of fs.readdirSync(dir)) {
      // cmake-build-debug (CLion), build-release, out/build/x64-Debug (VS) …
      if (/^(cmake-build-|build[-_])/i.test(e)) c.push(path.join(dir, e));
    }
    const outBuild = path.join(dir, 'out', 'build');
    if (isDir(outBuild)) for (const e of fs.readdirSync(outBuild)) c.push(path.join(outBuild, e));
  } catch { /* ignore */ }
  return c;
}

function findCompileCommandsDir(fileDir, rootDir) {
  for (const dir of ancestors(fileDir, rootDir)) {
    for (const cand of candidateDbDirs(dir)) {
      if (isFile(path.join(cand, 'compile_commands.json'))) return cand;
    }
  }
  return null;
}

function findCMakeRoot(fileDir, rootDir) {
  let found = null;
  for (const dir of ancestors(fileDir, rootDir)) {
    if (isFile(path.join(dir, 'CMakeLists.txt'))) found = dir;
  }
  return found;
}

const HEADER_DIR_NAMES = ['include', 'inc', 'includes', 'headers', 'src', 'source'];

function fallbackIncludeArgs(fileDir, rootDir) {
  const dirs = [];
  for (const dir of ancestors(fileDir, rootDir)) {
    dirs.push(dir);
    for (const name of HEADER_DIR_NAMES) {
      const p = path.join(dir, name);
      if (isDir(p)) dirs.push(p);
    }
  }
  return [...new Set(dirs)].map((d) => `-I${d}`);
}

function generatedDbDir(storageDir, cmakeRoot) {
  const hash = crypto.createHash('sha1').update(cmakeRoot).digest('hex').slice(0, 12);
  return path.join(storageDir, 'cmake', `${path.basename(cmakeRoot)}-${hash}`);
}

function generateCompileCommands(cmake, cmakeRoot, outDir, extraArgs = [], timeoutMs = 180000) {
  fs.mkdirSync(outDir, { recursive: true });
  const args = ['-S', cmakeRoot, '-B', outDir, '-DCMAKE_EXPORT_COMPILE_COMMANDS=ON', ...extraArgs];
  return new Promise((resolve, reject) => {
    execFile(cmake, args, { timeout: timeoutMs, maxBuffer: 32 * 1024 * 1024 }, (err, stdout, stderr) => {
      const log = `${cmake} ${args.join(' ')}\n${stdout}${stderr}`;
      if (!err && isFile(path.join(outDir, 'compile_commands.json'))) return resolve({ dir: outDir, log });
      reject(Object.assign(err || new Error('compile_commands.json was not generated'), { log }));
    });
  });
}

module.exports = {
  ancestors, findCompileCommandsDir, findCMakeRoot, fallbackIncludeArgs,
  generatedDbDir, generateCompileCommands,
};

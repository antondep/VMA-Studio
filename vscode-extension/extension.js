'use strict';

const vscode = require('vscode');
const path = require('path');
const fs = require('fs');
const os = require('os');
const { expandVars, runAnalyzer, byteColumnToCharIndex } = require('./lib/runner');
const detect = require('./lib/detect');

const LANGS = new Set(['cpp', 'c']);
const SOURCE_EXT = new Set(['.c', '.cc', '.cpp', '.cxx', '.c++', '.h', '.hh', '.hpp', '.hxx', '.h++', '.ipp', '.tpp']);

let collection;
let output;
let status;
const running = new Map(); // файл -> дочірній процес (щоб скасовувати попередній запуск)
const timers = new Map();  // файл -> таймер debounce
let errorShown = false;
let storageDir;            // службова папка розширення (поза проєктом користувача)
const cmakeJobs = new Map(); // корінь CMake -> Promise<dir|null>
const cmakeFailed = new Set();
let workspaceScan = null;  // { cancel(), done, total } поточне сканування проєкту
let busyFiles = 0;

// ───────────────────────────── налаштування ─────────────────────────────

function getConfig(uri) {
  const c = vscode.workspace.getConfiguration('vmaAnalyzer', uri);
  const ws = vscode.workspace.getWorkspaceFolder(uri);
  const vars = {
    workspaceFolder: ws ? ws.uri.fsPath : path.dirname(uri.fsPath),
    fileDirname: path.dirname(uri.fsPath),
  };
  return {
    cwd: vars.workspaceFolder,
    // Порожнє значення (напр. стерте у Workspace) = значення за замовчуванням.
    exe: expandVars((c.get('executablePath') || '').trim() || 'vma-analyzer', vars),
    compilerArgs: (c.get('compilerArgs') || []).map((a) => expandVars(a, vars)),
    compileCommandsDir: expandVars(c.get('compileCommandsDir') || '', vars),
    rules: c.get('rules') || '',
    runOnSave: c.get('runOnSave'),
    runOnOpen: c.get('runOnOpen'),
    showCompilerErrors: c.get('showCompilerErrors'),
    timeoutSeconds: c.get('timeoutSeconds'),
    autoDetect: c.get('autoDetect'),
    autoGenerate: c.get('autoGenerateCompileCommands'),
    cmakePath: expandVars(c.get('cmakePath') || 'cmake', vars),
    cmakeArgs: (c.get('cmakeArgs') || []).map((a) => expandVars(a, vars)),
    hasWorkspace: !!ws,
  };
}

function isCandidate(uri) {
  return uri.scheme === 'file' && SOURCE_EXT.has(path.extname(uri.fsPath).toLowerCase());
}

// ───────────────────────────── CMake / прапорці ─────────────────────────────

/** Генерує (один раз на корінь) compile_commands.json для CMake-проєкту у службовій папці. */
function ensureCMakeDb(cmakeRoot, cfg) {
  if (cmakeJobs.has(cmakeRoot)) return cmakeJobs.get(cmakeRoot);
  const outDir = detect.generatedDbDir(storageDir, cmakeRoot);
  if (fs.existsSync(path.join(outDir, 'compile_commands.json'))) {
    const p = Promise.resolve(outDir);
    cmakeJobs.set(cmakeRoot, p);
    return p;
  }
  if (cmakeFailed.has(cmakeRoot)) return Promise.resolve(null);

  status.text = '$(sync~spin) VMA: CMake';
  status.tooltip = `Generating compile_commands.json for ${cmakeRoot}…`;
  output.appendLine(`Configuring CMake project ${cmakeRoot} → ${outDir}`);
  const job = detect.generateCompileCommands(cfg.cmakePath, cmakeRoot, outDir, cfg.cmakeArgs)
    .then((r) => { output.appendLine('CMake configure: OK'); return r.dir; })
    .catch((e) => {
      output.appendLine(`CMake configure failed – falling back to include-folder guessing.\n${e.log || e.message}`);
      cmakeFailed.add(cmakeRoot);
      cmakeJobs.delete(cmakeRoot);
      return null;
    });
  cmakeJobs.set(cmakeRoot, job);
  return job;
}

/**
 * Визначає, з якими прапорцями компілювати файл:
 *  1) явне налаштування compileCommandsDir;
 *  2) готовий compile_commands.json у проєкті (корінь, build/, cmake-build-* …);
 *  3) CMakeLists.txt → генеруємо compile_commands.json самі;
 *  4) інакше – compilerArgs + -I для папки файлу та типових include/src.
 */
async function resolveBuildConfig(file, cfg) {
  if (cfg.compileCommandsDir) return { ...cfg, how: `compile_commands.json from settings (${cfg.compileCommandsDir})` };

  const fileDir = path.dirname(file);
  const root = cfg.hasWorkspace ? cfg.cwd : null;

  if (cfg.autoDetect !== false) {
    const found = detect.findCompileCommandsDir(fileDir, root);
    if (found) return { ...cfg, compileCommandsDir: found, how: `found ${path.join(found, 'compile_commands.json')}` };

    if (cfg.autoGenerate !== false) {
      const cmakeRoot = detect.findCMakeRoot(fileDir, root);
      if (cmakeRoot) {
        const dir = await ensureCMakeDb(cmakeRoot, cfg);
        if (dir) return { ...cfg, compileCommandsDir: dir, how: `generated from ${path.join(cmakeRoot, 'CMakeLists.txt')}` };
      }
    }
  }

  // Без бази компіляції: підбираємо мову і шляхи самі.
  const ext = path.extname(file).toLowerCase();
  let args = [...cfg.compilerArgs];
  if (ext === '.c') {
    args = args.filter((a) => !/^-std=(c|gnu)\+\+/.test(a)); // -std=c++20 для C-файлу = помилка
  } else if (ext === '.h') {
    args.unshift('-x', 'c++'); // Clang за замовчуванням вважає .h кодом на C
  }
  const includes = cfg.autoDetect !== false ? detect.fallbackIncludeArgs(fileDir, root) : [];
  return {
    ...cfg,
    compilerArgs: [...args, ...includes],
    how: includes.length ? `compilerArgs + ${includes.length} guessed include dir(s)` : 'compilerArgs from settings',
  };
}

// ───────────────────────────── діагностики ─────────────────────────────

/** Текст рядків файлу: з відкритого редактора, або з диска. */
function lineSource(file) {
  const doc = vscode.workspace.textDocuments.find((t) => t.uri.fsPath === file);
  if (doc) return { lineCount: doc.lineCount, line: (i) => doc.lineAt(i).text };
  let lines = [''];
  try { lines = fs.readFileSync(file, 'utf8').split(/\r?\n/); } catch { /* ignore */ }
  return { lineCount: lines.length, line: (i) => lines[i] || '' };
}

/** Перетворює діагностику аналізатора на vscode.Diagnostic. */
function toVsDiagnostic(d, src) {
  const clampLine = (l) => Math.min(Math.max(l - 1, 0), Math.max(src.lineCount - 1, 0));
  const toPos = (p) => {
    const line = clampLine(p.line);
    return new vscode.Position(line, byteColumnToCharIndex(src.line(line), p.column));
  };

  let range = new vscode.Range(toPos(d.range.start), toPos(d.range.end));
  if (range.isEmpty) {
    // Для помилок Clang маємо лише точку – підкреслюємо слово під нею.
    const text = src.line(range.start.line);
    let e = range.start.character;
    while (e < text.length && /[\w"<>./]/.test(text[e])) e++;
    if (e === range.start.character) e++;
    range = new vscode.Range(range.start, new vscode.Position(range.start.line, e));
  }

  const severity = d.severity === 'error' ? vscode.DiagnosticSeverity.Error : vscode.DiagnosticSeverity.Warning;
  const diag = new vscode.Diagnostic(range, d.message, severity);
  diag.source = d.source;
  if (d.rule) diag.code = `V${d.rule}`;
  return diag;
}

/** Оновлює рядок стану: загальна кількість попереджень у проєкті. */
function updateStatus() {
  if (workspaceScan) {
    status.text = `$(sync~spin) VMA ${workspaceScan.done}/${workspaceScan.total}`;
    status.tooltip = 'Analyzing project… (click to show log)';
    status.show();
    return;
  }
  if (busyFiles > 0) {
    status.text = '$(sync~spin) VMA';
    status.tooltip = 'Analyzing…';
    status.show();
    return;
  }
  let warnings = 0;
  let errors = 0;
  let files = 0;
  collection.forEach((_uri, diags) => {
    if (diags.length) files++;
    for (const d of diags) {
      if (d.severity === vscode.DiagnosticSeverity.Error) errors++;
      else warnings++;
    }
  });
  if (errors > 0) {
    status.text = `$(error) ${errors} $(warning) ${warnings} VMA`;
    status.tooltip = `${warnings} warning(s), ${errors} compilation error(s) in ${files} file(s). Click to open Problems.`;
  } else if (warnings > 0) {
    status.text = `$(warning) VMA ${warnings}`;
    status.tooltip = `${warnings} warning(s) in ${files} file(s). Click to open Problems.`;
  } else {
    status.text = '$(check) VMA';
    status.tooltip = 'No issues found';
  }
  status.command = 'workbench.actions.view.problems';
  status.show();
}

function reportError(err, cfg) {
  status.text = '$(circle-slash) VMA';
  status.command = 'vmaAnalyzer.showOutput';
  status.tooltip = err.message;
  output.appendLine(`Error: ${err.message}`);
  if (errorShown) return;
  errorShown = true;
  if (err.code === 'ENOENT' || err.code === 'EACCES') {
    vscode.window.showErrorMessage(
      `VMA Analyzer: cannot run "${cfg.exe}". Build the analyzer or set "vmaAnalyzer.executablePath".`,
      'Open Settings'
    ).then((pick) => { if (pick) vscode.commands.executeCommand('workbench.action.openSettings', 'vmaAnalyzer.executablePath'); });
  } else {
    vscode.window.showErrorMessage(`VMA Analyzer: ${err.message}`, 'Show Log')
      .then((pick) => { if (pick) output.show(true); });
  }
}

/**
 * Аналізує один файл і записує результат у вкладку Problems.
 * Повертає true – успіх, false – файл пропущено/скасовано; кидає помилку, якщо аналізатор не запускається.
 */
async function analyzeFile(file, reason) {
  const uri = vscode.Uri.file(file);
  const cfg = await resolveBuildConfig(file, getConfig(uri));

  const prev = running.get(file);
  if (prev) prev.kill();

  let child;
  busyFiles++;
  if (!workspaceScan) updateStatus();
  try {
    const res = await runAnalyzer(cfg.exe, file, cfg, {
      cwd: cfg.cwd,
      onSpawn: (c) => { child = c; running.set(file, c); },
    });
    if (running.get(file) !== child) return false; // за цей час почався новіший запуск

    output.appendLine(`[${new Date().toLocaleTimeString()}] (${reason}) ${path.relative(cfg.cwd, file) || file}: flags = ${cfg.how}`);
    output.appendLine(`  ${cfg.exe} ${res.args.join(' ')} → exit ${res.exitCode}, ${res.diagnostics.length} issue(s)`);
    if (res.stderr.trim() && reason !== 'project') output.appendLine(res.stderr.trimEnd());

    // Групуємо за файлами (помилки компіляції можуть бути у заголовках).
    const byFile = new Map([[file, []]]);
    const sources = new Map();
    for (const d of res.diagnostics) {
      const target = path.resolve(cfg.cwd, d.file);
      if (!sources.has(target)) sources.set(target, lineSource(target));
      if (!byFile.has(target)) byFile.set(target, []);
      byFile.get(target).push(toVsDiagnostic(d, sources.get(target)));
    }
    for (const [f, diags] of byFile) {
      // Не затираємо попередження іншого файлу помилками компіляції з цього.
      if (f !== file) diags.push(...(collection.get(vscode.Uri.file(f)) || []).filter((x) => x.source === 'VMA'));
      collection.set(vscode.Uri.file(f), diags);
    }
    return true;
  } finally {
    busyFiles--;
    if (running.get(file) === child) running.delete(file);
    if (!workspaceScan) updateStatus();
  }
}

async function analyzeSafe(file, reason) {
  try {
    await analyzeFile(file, reason);
  } catch (err) {
    reportError(err, getConfig(vscode.Uri.file(file)));
  }
}

function schedule(uri, reason, delay = 150) {
  if (!isCandidate(uri)) return;
  const key = uri.toString();
  clearTimeout(timers.get(key));
  timers.set(key, setTimeout(() => {
    timers.delete(key);
    analyzeSafe(uri.fsPath, reason);
  }, delay));
}

// ───────────────────────────── весь проєкт ─────────────────────────────

async function findProjectFiles() {
  const c = vscode.workspace.getConfiguration('vmaAnalyzer');
  const exclude = c.get('exclude') || [];
  const max = c.get('maxProjectFiles') || 1000;
  const include = `**/*.{${[...SOURCE_EXT].map((e) => e.slice(1)).join(',')}}`;
  const excludeGlob = exclude.length ? `{${exclude.join(',')}}` : undefined;
  const uris = await vscode.workspace.findFiles(include, excludeGlob, max + 1);
  return { files: uris.map((u) => u.fsPath).sort().slice(0, max), truncated: uris.length > max, max };
}

async function analyzeProject(trigger) {
  if (!vscode.workspace.workspaceFolders) {
    vscode.window.showInformationMessage('VMA Analyzer: open a folder to analyze the whole project.');
    return;
  }
  if (workspaceScan) workspaceScan.cancel();

  const { files, truncated, max } = await findProjectFiles();
  if (!files.length) return;
  if (truncated) output.appendLine(`Project has more than ${max} C/C++ files – only the first ${max} are analyzed (setting vmaAnalyzer.maxProjectFiles).`);

  const scan = { done: 0, total: files.length, cancelled: false, cancel() { this.cancelled = true; } };
  workspaceScan = scan;
  collection.clear();
  output.appendLine(`=== Analyzing project: ${files.length} file(s) (${trigger}) ===`);
  const started = Date.now();

  const location = trigger === 'command' ? vscode.ProgressLocation.Notification : vscode.ProgressLocation.Window;
  await vscode.window.withProgress(
    { location, title: 'VMA: analyzing project', cancellable: true },
    async (progress, token) => {
      token.onCancellationRequested(() => scan.cancel());
      const jobs = Math.max(1, Math.min(vscode.workspace.getConfiguration('vmaAnalyzer').get('parallelJobs') || Math.ceil(os.cpus().length / 2), 16));
      let next = 0;
      let fatal = null;

      const worker = async () => {
        while (!scan.cancelled && !fatal && next < files.length) {
          const file = files[next++];
          try {
            await analyzeFile(file, 'project');
          } catch (err) {
            if (err.code === 'ENOENT' || err.code === 'EACCES') fatal = err; // без бінарника далі немає сенсу
            else output.appendLine(`  ${path.basename(file)}: ${err.message}`);
          }
          scan.done++;
          progress.report({ message: `${scan.done}/${scan.total} – ${path.basename(file)}`, increment: 100 / scan.total });
          updateStatus();
        }
      };
      await Promise.all(Array.from({ length: jobs }, worker));
      if (fatal) reportError(fatal, getConfig(vscode.Uri.file(files[0])));
    }
  );

  if (workspaceScan === scan) workspaceScan = null;
  let total = 0;
  let withIssues = 0;
  collection.forEach((_u, d) => { total += d.length; if (d.length) withIssues++; });
  output.appendLine(`=== Done in ${((Date.now() - started) / 1000).toFixed(1)}s: ${total} issue(s) in ${withIssues} file(s)${scan.cancelled ? ' (cancelled)' : ''} ===`);
  updateStatus();

  if (trigger === 'command' && !scan.cancelled) {
    const msg = total ? `VMA: ${total} issue(s) in ${withIssues} file(s).` : 'VMA: no issues found in the project.';
    vscode.window.showInformationMessage(msg, ...(total ? ['Show Problems'] : []))
      .then((pick) => { if (pick) vscode.commands.executeCommand('workbench.actions.view.problems'); });
  }
}

// ───────────────────────────── активація ─────────────────────────────

function activate(context) {
  storageDir = context.globalStorageUri.fsPath;
  collection = vscode.languages.createDiagnosticCollection('vma');
  output = vscode.window.createOutputChannel('VMA Analyzer');
  status = vscode.window.createStatusBarItem(vscode.StatusBarAlignment.Left, 10);
  status.command = 'vmaAnalyzer.showOutput';
  status.text = 'VMA';

  context.subscriptions.push(
    collection,
    output,
    status,
    vscode.commands.registerCommand('vmaAnalyzer.analyzeFile', () => {
      const ed = vscode.window.activeTextEditor;
      if (ed) analyzeSafe(ed.document.uri.fsPath, 'manual');
    }),
    vscode.commands.registerCommand('vmaAnalyzer.analyzeProject', () => analyzeProject('command')),
    vscode.commands.registerCommand('vmaAnalyzer.clear', () => { collection.clear(); updateStatus(); }),
    vscode.commands.registerCommand('vmaAnalyzer.showOutput', () => output.show(true)),
    vscode.commands.registerCommand('vmaAnalyzer.regenerate', () => {
      resetCMake();
      analyzeProject('re-detect');
    }),

    vscode.workspace.onDidSaveTextDocument((doc) => {
      // Змінився CMakeLists.txt → згенеруємо compile_commands.json заново і перевіримо проєкт.
      const base = path.basename(doc.uri.fsPath);
      if (base === 'CMakeLists.txt' || base.endsWith('.cmake')) {
        resetCMake();
        analyzeProject('CMakeLists.txt changed');
        return;
      }
      if (getConfig(doc.uri).runOnSave) schedule(doc.uri, 'save');
    }),
    vscode.workspace.onDidOpenTextDocument((doc) => {
      if (!LANGS.has(doc.languageId) || !getConfig(doc.uri).runOnOpen) return;
      // Файл уже перевірено разом із проєктом – повторно не запускаємо.
      if (workspaceScan || collection.has(doc.uri)) return;
      schedule(doc.uri, 'open', 300);
    }),
    vscode.workspace.onDidDeleteFiles((e) => {
      for (const uri of e.files) collection.delete(uri);
      updateStatus();
    }),
    vscode.workspace.onDidRenameFiles((e) => {
      for (const f of e.files) {
        collection.delete(f.oldUri);
        schedule(f.newUri, 'rename');
      }
    }),
    vscode.workspace.onDidChangeConfiguration((e) => {
      if (!e.affectsConfiguration('vmaAnalyzer')) return;
      errorShown = false;
      analyzeProject('settings changed');
    })
  );

  const onStartup = vscode.workspace.getConfiguration('vmaAnalyzer').get('analyzeProjectOnStartup');
  if (onStartup !== false && vscode.workspace.workspaceFolders) {
    analyzeProject('startup');
  } else {
    for (const doc of vscode.workspace.textDocuments) {
      if (LANGS.has(doc.languageId) && getConfig(doc.uri).runOnOpen) schedule(doc.uri, 'startup', 300);
    }
  }
  updateStatus();
}

function resetCMake() {
  cmakeJobs.clear();
  cmakeFailed.clear();
  try { fs.rmSync(path.join(storageDir, 'cmake'), { recursive: true, force: true }); } catch { /* ignore */ }
}

function deactivate() {
  if (workspaceScan) workspaceScan.cancel();
  for (const p of running.values()) p.kill();
  for (const t of timers.values()) clearTimeout(t);
}

module.exports = { activate, deactivate };

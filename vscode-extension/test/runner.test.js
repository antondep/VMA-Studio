'use strict';
// Запуск: ANALYZER=/path/to/analyzer SAMPLE=/path/to/main.cpp node test/runner.test.js
const assert = require('assert');
const fs = require('fs');
const os = require('os');
const path = require('path');
const r = require('../lib/runner');

const exe = process.env.ANALYZER;
const sample = process.env.SAMPLE;

(async () => {
  // byteColumnToCharIndex: кирилиця = 2 байти на символ
  assert.strictEqual(r.byteColumnToCharIndex('int x = 1;', 5), 4);
  assert.strictEqual(r.byteColumnToCharIndex('/*ії*/ a = a;', 10), 7);
  assert.strictEqual(r.expandVars('${workspaceFolder}/build/analyzer', { workspaceFolder: '/w' }), '/w/build/analyzer');
  assert.deepStrictEqual(r.buildArgs('/f.cpp', { rules: '501', compilerArgs: ['-std=c++20'] }),
    ['--format=json', '--rules=501', '/f.cpp', '--', '-std=c++20']);
  assert.deepStrictEqual(r.buildArgs('/f.cpp', { compileCommandsDir: '/b' }), ['--format=json', '-p', '/b', '/f.cpp']);

  const cfg = { compilerArgs: ['-std=c++20'], showCompilerErrors: true };
  const res = await r.runAnalyzer(exe, sample, cfg);
  assert.strictEqual(res.exitCode, 1);
  const rules = res.diagnostics.map((d) => d.rule).sort();
  assert.deepStrictEqual(rules, [501, 502, 517, 523, 560, 570, 593, 606]);
  const d501 = res.diagnostics.find((d) => d.rule === 501);
  assert.deepStrictEqual(d501.range, { start: { line: 5, column: 16 }, end: { line: 5, column: 21 } });
  console.log('✔ all 8 rules, ranges ok');

  const only = await r.runAnalyzer(exe, sample, { ...cfg, rules: '593' });
  assert.deepStrictEqual(only.diagnostics.map((d) => d.rule), [593]);
  console.log('✔ rules filter');

  const tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'vma-'));
  const clean = path.join(tmp, 'clean.cpp');
  fs.writeFileSync(clean, 'int main() { return 0; }\n');
  const ok = await r.runAnalyzer(exe, clean, cfg);
  assert.strictEqual(ok.exitCode, 0);
  assert.strictEqual(ok.diagnostics.length, 0);
  console.log('✔ clean file');

  const broken = path.join(tmp, 'broken.cpp');
  fs.writeFileSync(broken, 'void f(int a) {\n  a = a;\n  int x = ;\n}\n');
  const br = await r.runAnalyzer(exe, broken, cfg);
  assert.strictEqual(br.exitCode, 2);
  const err = br.diagnostics.find((d) => d.severity === 'error');
  assert.ok(err && err.range.start.line === 3, 'compiler error parsed');
  console.log('✔ compile errors parsed:', err.message, '| analyzer warnings still:', br.diagnostics.filter((d) => d.rule).length);

  const multi = path.join(tmp, 'multi.cpp');
  fs.writeFileSync(multi, 'void f(int x) {\n  if (x == 1 &&\n      x == 2) {}\n}\n');
  const ml = await r.runAnalyzer(exe, multi, cfg);
  console.log('✔ multi-line range:', JSON.stringify(ml.diagnostics[0].range));

  await assert.rejects(r.runAnalyzer('/nope/analyzer', clean, cfg), (e) => e.code === 'ENOENT');
  console.log('✔ missing binary → ENOENT');
  console.log('ALL TESTS PASSED');
})().catch((e) => { console.error(e); process.exit(1); });

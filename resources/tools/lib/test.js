'use strict';

// Self-contained C test harness.
//
// Each *.c file under resources/tools/tests is a small program with a wmain()
// that returns 0 on success. A test may list extra sources to compile and link
// alongside it with a "uses:" directive in a leading comment, for example:
//
//   // uses: PathHelper.c
//
// The runner compiles every test with the project's Visual Studio toolset and
// runs it, so the helpers under test are exercised with the same compiler and
// C runtime flags as the real build.

const fs = require('fs');
const path = require('path');
const { run, runShell } = require('./exec');
const { ensureDir, exists } = require('./fsx');
const logger = require('./logger');
const paths = require('./paths');
const vs = require('./vs');

const TEST_EXTENSION = '.c';
const USES_RE = /^\s*\/\/\s*uses:\s*(.+)$/gm;

function listTests() {
  if (!exists(paths.tests)) {
    return [];
  }
  return fs
    .readdirSync(paths.tests)
    .filter((name) => name.toLowerCase().endsWith(TEST_EXTENSION))
    .sort()
    .map((name) => path.join(paths.tests, name));
}

function parseUses(file) {
  const text = fs.readFileSync(file, 'utf8');
  const sources = [];
  let match;
  USES_RE.lastIndex = 0;
  while ((match = USES_RE.exec(text)) !== null) {
    for (const token of match[1].split(',')) {
      const name = token.trim();
      if (name) {
        sources.push(path.join(paths.src, name));
      }
    }
  }
  return sources;
}

function outputPath(testFile) {
  const name = path.basename(testFile, TEST_EXTENSION);
  return path.join(paths.bin, 'tests', `${name}.exe`);
}

// Integration tests launch the real application. Prefer an explicit
// NP2_TEST_EXE, otherwise use the x64 build directory.
function findAppExecutable() {
  if (process.env.NP2_TEST_EXE) {
    return process.env.NP2_TEST_EXE;
  }
  const candidates = [
    path.join(paths.bin, 'x64', 'Release', 'notepad2_x64.exe'),
    path.join(paths.bin, 'x64', 'Debug', 'notepad2_x64.exe'),
  ];
  return candidates.find((candidate) => exists(candidate)) || null;
}

async function runTest(info, testFile) {
  const name = path.basename(testFile, TEST_EXTENSION);
  const sources = [testFile, ...parseUses(testFile)];
  const exe = outputPath(testFile);

  for (const source of sources) {
    if (!exists(source)) {
      throw new Error(`missing source for ${name}: ${source}`);
    }
  }

  const outDir = path.dirname(exe);
  ensureDir(outDir);

  const arch = vs.vcvarsArgument('x64');
  const quotes = (value) => `"${value}"`;
  // Compile with the working directory set to the output folder so the object
  // files land next to the executable (cl writes .obj to the current directory).
  const compileLine =
    `call ${quotes(info.vcvarsall)} ${arch} >nul && ` +
    `cl /nologo /W4 /WX /MT /DUNICODE /D_UNICODE /D_CRT_SECURE_NO_WARNINGS ` +
    `/I ${quotes(paths.src)} ` +
    `/I ${quotes(path.join(paths.scintilla, 'include'))} ` +
    `/I ${quotes(path.join(paths.lexilla, 'include'))} ` +
    `/I ${quotes(path.join(paths.mimalloc, 'include'))} ` +
    `${sources.map(quotes).join(' ')} ` +
    `/Fe:${quotes(exe)}`;

  logger.step(`Compile ${name}`);
  const compile = await runShell(compileLine, { cwd: outDir });
  if (compile.code !== 0) {
    if (compile.stdout.trim()) {
      process.stdout.write(compile.stdout);
    }
    if (compile.stderr.trim()) {
      process.stderr.write(compile.stderr);
    }
    return { name, passed: false, reason: 'compile failed' };
  }

  const env = { ...process.env };
  const app = findAppExecutable();
  if (app) {
    env.NP2_TEST_EXE = app;
  }

  logger.step(`Run ${name}`);
  const result = await run(exe, [], { cwd: paths.root, inherit: true, env });
  if (result.code === 77) {
    return { name, skipped: true, reason: 'skipped' };
  }
  return { name, passed: result.code === 0, reason: `exit code ${result.code}` };
}

async function test({ only = null } = {}) {
  const allTests = listTests();
  if (allTests.length === 0) {
    throw new Error(`no test sources found in ${paths.tests}`);
  }

  const selected = only
    ? allTests.filter((file) => path.basename(file, TEST_EXTENSION) === only)
    : allTests;

  if (selected.length === 0) {
    throw new Error(`unknown test "${only}"`);
  }

  const info = await vs.describe();
  if (!info.exists.vcvarsall) {
    throw new Error('Visual Studio build tools are incomplete (vcvarsall.bat missing)');
  }

  const results = [];
  for (const testFile of selected) {
    try {
      results.push(await runTest(info, testFile));
    } catch (error) {
      results.push({ name: path.basename(testFile, TEST_EXTENSION), passed: false, reason: error.message });
    }
  }

  let failed = 0;
  let skipped = 0;
  for (const result of results) {
    if (result.skipped) {
      logger.warn(`${result.name} skipped`);
      skipped++;
    } else if (result.passed) {
      logger.ok(`${result.name} passed`);
    } else {
      logger.error(`${result.name} failed (${result.reason})`);
      failed++;
    }
  }

  if (failed > 0) {
    throw new Error(`${failed} test(s) failed`);
  }
  const ran = results.length - skipped;
  logger.ok(`All ${ran} test(s) passed${skipped ? `, ${skipped} skipped` : ''}`);
  return results;
}

module.exports = { test, listTests };

'use strict';

const fs = require('fs');
const path = require('path');
const { walk, relativeToRoot } = require('./fsx');
const logger = require('./logger');
const paths = require('./paths');
const text = require('./text');

// ANSI Win32 entry points that should be avoided in favour of the wide (W)
// or extended (ExW) variants. Keep this list focused on functions that are
// actually reachable from this project.
const ANSI_APIS = [
  'CreateFileA',
  'CreateDirectoryA',
  'DeleteFileA',
  'MoveFileA',
  'MoveFileExA',
  'CopyFileA',
  'FindFirstFileA',
  'FindNextFileA',
  'GetModuleFileNameA',
  'GetModuleHandleA',
  'GetFullPathNameA',
  'GetCurrentDirectoryA',
  'SetCurrentDirectoryA',
  'GetTempPathA',
  'GetTempFileNameA',
  'GetFileAttributesA',
  'SetFileAttributesA',
  'GetEnvironmentVariableA',
  'SetEnvironmentVariableA',
  'ExpandEnvironmentStringsA',
  'LoadLibraryA',
  // GetProcAddress has no wide variant: it is the correct way to resolve
  // dynamically loaded entry points, so it is intentionally not flagged.
  'GetPrivateProfileStringA',
  'WritePrivateProfileStringA',
  'GetPrivateProfileSectionA',
  'WritePrivateProfileSectionA',
  'GetStartupInfoA',
  'CreateProcessA',
  'ShellExecuteA',
  'WinExec',
  'MessageBoxA',
  'GetWindowTextA',
  'SetWindowTextA',
  'SendMessageA',
  'PostMessageA',
  'RegisterClassA',
  'CreateWindowExA',
  'DrawTextA',
  'GetKeyNameTextA',
  'OpenFile',
];

const ANSI_RE = new RegExp(`\\b(${ANSI_APIS.join('|')})\\s*\\(`, 'g');

const SOURCE_EXTENSIONS = ['.c', '.h', '.cpp', '.cc', '.cxx'];
const LINE_ENDINGS = /\r\n|\r|\n/;

function lineNumberAt(text, index) {
  return text.slice(0, index).split(LINE_ENDINGS).length;
}

// Blank out // and /* */ comments while preserving length and line breaks, so
// matches found in the result map back to the original line numbers. String and
// character literals are tracked so comment markers inside them are ignored.
function stripComments(text) {
  const out = text.split('');
  const n = text.length;
  let i = 0;
  let state = 'normal';

  const blank = (index) => {
    if (index < n && out[index] !== '\n' && out[index] !== '\r') out[index] = ' ';
  };

  while (i < n) {
    const c = text[i];
    const d = i + 1 < n ? text[i + 1] : '';

    if (state === 'normal') {
      if (c === '/' && d === '/') { state = 'line'; blank(i); blank(i + 1); i += 2; continue; }
      if (c === '/' && d === '*') { state = 'block'; blank(i); blank(i + 1); i += 2; continue; }
      if (c === '"') { state = 'string'; i++; continue; }
      if (c === "'") { state = 'char'; i++; continue; }
      i++;
    } else if (state === 'line') {
      if (c === '\n' || c === '\r') { state = 'normal'; i++; continue; }
      blank(i); i++;
    } else if (state === 'block') {
      if (c === '*' && d === '/') { blank(i); blank(i + 1); state = 'normal'; i += 2; continue; }
      blank(i); i++;
    } else if (state === 'string') {
      if (c === '\\') { i += 2; continue; }
      if (c === '"') state = 'normal';
      i++;
    } else if (state === 'char') {
      if (c === '\\') { i += 2; continue; }
      if (c === "'") state = 'normal';
      i++;
    }
  }

  return out.join('');
}

// Parse inline opt-outs from a source line. A comment of the form
//   // check:allow <rule>[,<rule>...]
// or, with no rule, `// check:allow`, suppresses findings for that rule (or all
// rules) on the same line. Returns a Set of rule names, or null for "all".
function allowedRules(line) {
  const match = line.match(/check:allow(?:\s+([a-z0-9,\s-]+))?/i);
  if (!match) {
    return null;
  }
  const list = (match[1] || '').trim();
  if (!list) {
    return new Set(); // empty Set means "all rules on this line"
  }
  return new Set(list.split(',').map((name) => name.trim()).filter(Boolean));
}

function isAllowed(allowances, line, rule) {
  const rules = allowances.get(line);
  if (!rules) {
    return false;
  }
  return rules.size === 0 || rules.has(rule);
}

function scanFile(file) {
  const text = fs.readFileSync(file, 'utf8');
  const code = stripComments(text);
  const relative = relativeToRoot(file, paths.root);
  const problems = [];

  // Collect inline allow comments keyed by line number.
  const allowances = new Map();
  text.split(/\r?\n/).forEach((line, index) => {
    const rules = allowedRules(line);
    if (rules) {
      allowances.set(index + 1, rules);
    }
  });

  // Trailing whitespace.
  text.split(/\r?\n/).forEach((line, index) => {
    if (/[ \t]+$/.test(line)) {
      problems.push({ file: relative, line: index + 1, rule: 'trailing-whitespace', message: 'trailing whitespace' });
    }
  });

  // Mixed line endings within a single file.
  const hasCrlf = /\r\n/.test(text);
  const hasBareLf = /(^|[^\r])\n/.test(text);
  if (hasCrlf && hasBareLf) {
    problems.push({ file: relative, line: 1, rule: 'mixed-line-endings', message: 'file mixes CRLF and LF line endings' });
  }

  // ANSI Win32 APIs (comments are ignored via `code`).
  for (const match of code.matchAll(ANSI_RE)) {
    const line = lineNumberAt(code, match.index);
    if (isAllowed(allowances, line, 'ansi-api')) continue;
    problems.push({
      file: relative,
      line,
      rule: 'ansi-api',
      message: `avoid ${match[1]}; prefer the W or ExW variant`,
    });
  }

  // MAX_PATH is the classic length limit we want to move away from. Only real
  // code is scanned, so prose in comments does not inflate the count.
  const maxPathRe = /\bMAX_PATH\b/g;
  for (const match of code.matchAll(maxPathRe)) {
    const line = lineNumberAt(code, match.index);
    if (isAllowed(allowances, line, 'max-path')) continue;
    problems.push({
      file: relative,
      line,
      rule: 'max-path',
      message: 'MAX_PATH fixed-size path buffer; consider a dynamic/wide path',
    });
  }

  return problems;
}

const VERSION_RE = /^\d\d\.\d\d\.\d\d$/;
const CHANGELOG_HASH_RE = /\(([0-9a-f]{7,40})(?:, [0-9a-f]{7,40})*\)$/;

// Keeps version.txt and the newest section of changelog.txt in sync: the
// version is the build date, the changelog heading is that same value, and
// every change line, in the fork and upstream sections alike, ends with the
// plain commit hash that introduced it.
function checkVersioning() {
  const versionFile = path.join(paths.root, 'version.txt');
  const changelogFile = path.join(paths.root, 'changelog.txt');
  const problems = [];
  const report = (file, line, rule, message) => {
    problems.push({ file: relativeToRoot(file, paths.root), line, rule, message });
  };

  const version = fs.existsSync(versionFile)
    ? fs.readFileSync(versionFile, 'utf8').trim()
    : '';
  if (!VERSION_RE.test(version)) {
    report(versionFile, 1, 'version-format', 'version.txt must hold a YY.MM.DD date');
  }

  if (!fs.existsSync(changelogFile)) {
    report(changelogFile, 1, 'changelog-version', 'changelog.txt is missing');
    return problems;
  }

  const lines = fs.readFileSync(changelogFile, 'utf8').split(/\r\n|\r|\n/);
  const upstream = lines.findIndex((line) => line.startsWith('Upstream history'));
  const forkLines = upstream >= 0 ? lines.slice(0, upstream) : lines;
  const heading = forkLines.findIndex((line) => VERSION_RE.test(line.trim()));

  if (heading < 0) {
    report(changelogFile, 1, 'changelog-version', 'no version heading before Upstream history');
  } else if (VERSION_RE.test(version) && forkLines[heading].trim() !== version) {
    report(
      changelogFile,
      heading + 1,
      'changelog-version',
      `newest section is ${forkLines[heading].trim()} but version.txt is ${version}`,
    );
  }

  for (let i = heading >= 0 ? heading + 1 : 0; i < lines.length; i++) {
    const line = lines[i];
    if (!/^[-+*] /.test(line)) continue;
    if (!CHANGELOG_HASH_RE.test(line)) {
      report(
        changelogFile,
        i + 1,
        'changelog-hash',
        'change lines must end with the commit hash in parentheses',
      );
    }
  }

  return problems;
}

function check({ strict = false, quiet = false } = {}) {
  const files = walk(paths.src, { extensions: SOURCE_EXTENSIONS });
  const code = [];
  for (const file of files) {
    code.push(...scanFile(file));
  }

  const textResult = text.check();
  const versionProblems = checkVersioning();
  const all = code.concat(textResult.problems, versionProblems);

  const byRule = new Map();
  for (const problem of all) {
    byRule.set(problem.rule, (byRule.get(problem.rule) || 0) + 1);
  }

  if (!quiet) {
    for (const problem of all) {
      logger.warn(`${problem.file}:${problem.line} [${problem.rule}] ${problem.message}`);
    }
  }

  logger.info(`Scanned ${files.length} source files, found ${code.length} issue(s)`);
  logger.info(`Checked ${textResult.files} text files, found ${textResult.problems.length} issue(s)`);
  logger.info(`Checked version.txt and changelog.txt, found ${versionProblems.length} issue(s)`);
  for (const [rule, count] of byRule) {
    logger.info(`  ${rule}: ${count}`);
  }

  if (strict && all.length > 0) {
    throw new Error(`${all.length} code-quality issue(s) found`);
  }
  return all;
}

module.exports = { check, ANSI_APIS };

'use strict';

const fs = require('fs');
const path = require('path');
const { walk, relativeToRoot } = require('./fsx');
const logger = require('./logger');
const paths = require('./paths');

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
  'GetProcAddress',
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

function scanFile(file) {
  const text = fs.readFileSync(file, 'utf8');
  const relative = relativeToRoot(file, paths.root);
  const problems = [];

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

  // ANSI Win32 APIs.
  for (const match of text.matchAll(ANSI_RE)) {
    problems.push({
      file: relative,
      line: lineNumberAt(text, match.index),
      rule: 'ansi-api',
      message: `avoid ${match[1]}; prefer the W or ExW variant`,
    });
  }

  // MAX_PATH is the classic length limit we want to move away from.
  const maxPathRe = /\bMAX_PATH\b/g;
  for (const match of text.matchAll(maxPathRe)) {
    problems.push({
      file: relative,
      line: lineNumberAt(text, match.index),
      rule: 'max-path',
      message: 'MAX_PATH fixed-size path buffer; consider a dynamic/wide path',
    });
  }

  return problems;
}

function check({ strict = false, quiet = false } = {}) {
  const files = walk(paths.src, { extensions: SOURCE_EXTENSIONS });
  const all = [];
  for (const file of files) {
    all.push(...scanFile(file));
  }

  const byRule = new Map();
  for (const problem of all) {
    byRule.set(problem.rule, (byRule.get(problem.rule) || 0) + 1);
  }

  if (!quiet) {
    for (const problem of all) {
      logger.warn(`${problem.file}:${problem.line} [${problem.rule}] ${problem.message}`);
    }
  }

  logger.info(`Scanned ${files.length} source files, found ${all.length} issue(s)`);
  for (const [rule, count] of byRule) {
    logger.info(`  ${rule}: ${count}`);
  }

  if (strict && all.length > 0) {
    throw new Error(`${all.length} code-quality issue(s) found`);
  }
  return all;
}

module.exports = { check, ANSI_APIS };

'use strict';

const fs = require('fs');
const path = require('path');
const { walk, relativeToRoot } = require('./fsx');
const paths = require('./paths');

// Every text file in the repository, vendored libraries included, is stored as
// UTF-8 without a byte order mark and checked out with Windows (CRLF) line
// endings. Only build output and the binary assets listed below are exempt.
const SKIP_DIRECTORIES = ['.git', '.vs', 'node_modules'];

// Only the build output directory at the root is skipped. Skipping every
// directory called "bin" would also skip resources/tools/bin, whose wrappers
// are text files like any other.
const EXCLUDED_DIRECTORIES = [path.join(paths.root, 'bin')];

const BINARY_EXTENSIONS = new Set([
  '.7z', '.bin', '.bmp', '.cur', '.gif', '.ico', '.jpeg', '.jpg', '.pdf',
  '.png', '.ttf', '.wav', '.zip',
]);

// Resource scripts are compiled with #pragma code_page(1252), so rc.exe would
// transcode any non-ASCII character. Keeping them ASCII avoids surprises.
const ASCII_ONLY_EXTENSIONS = new Set(['.rc']);

const UTF8_BOM = Buffer.from([0xEF, 0xBB, 0xBF]);
const SAMPLE_SIZE = 8192;

// A file is binary when its extension says so, or when it has no byte order
// mark and contains a NUL byte. UTF-16 text is therefore still recognised.
function isBinary(file) {
  if (BINARY_EXTENSIONS.has(path.extname(file).toLowerCase())) {
    return true;
  }

  const buffer = Buffer.alloc(SAMPLE_SIZE);
  const descriptor = fs.openSync(file, 'r');
  const read = fs.readSync(descriptor, buffer, 0, SAMPLE_SIZE, 0);
  fs.closeSync(descriptor);

  const sample = buffer.subarray(0, read);
  const hasBom = (sample.length >= 2 && sample[0] === 0xFF && sample[1] === 0xFE) ||
    (sample.length >= 2 && sample[0] === 0xFE && sample[1] === 0xFF);
  return !hasBom && sample.includes(0);
}

// Every file the policy applies to, sorted for stable output.
function listFiles() {
  return walk(paths.root, { skipDirs: SKIP_DIRECTORIES })
    .filter((file) => !EXCLUDED_DIRECTORIES.some((dir) => file.startsWith(`${dir}${path.sep}`)))
    .filter((file) => !isBinary(file))
    .sort();
}

function swapBytes(buffer) {
  const swapped = Buffer.from(buffer);
  for (let i = 0; i + 1 < swapped.length; i += 2) {
    const low = swapped[i];
    swapped[i] = swapped[i + 1];
    swapped[i + 1] = low;
  }
  return swapped;
}

// Decode whatever encoding the file currently uses. The caller compares the
// reported encoding with the policy and can always get the text back.
function decode(buffer) {
  if (buffer.length >= 3 && buffer.subarray(0, 3).equals(UTF8_BOM)) {
    return { text: buffer.subarray(3).toString('utf8'), encoding: 'UTF-8 with BOM' };
  }
  if (buffer.length >= 2 && buffer[0] === 0xFF && buffer[1] === 0xFE) {
    return { text: buffer.subarray(2).toString('utf16le'), encoding: 'UTF-16 LE with BOM' };
  }
  if (buffer.length >= 2 && buffer[0] === 0xFE && buffer[1] === 0xFF) {
    return { text: swapBytes(buffer.subarray(2)).toString('utf16le'), encoding: 'UTF-16 BE with BOM' };
  }
  return { text: buffer.toString('utf8'), encoding: 'UTF-8' };
}

// The canonical form: no BOM, no lone CR, CRLF line endings, one final newline.
// Empty files stay empty instead of growing a blank line.
function encode(text) {
  const lines = text.replace(/\r\n/g, '\n').replace(/\r/g, '\n').replace(/^\uFEFF/, '');
  if (lines === '') {
    return Buffer.alloc(0);
  }
  const terminated = lines.endsWith('\n') ? lines : `${lines}\n`;
  return Buffer.from(terminated.replace(/\n/g, '\r\n'), 'utf8');
}

function inspect(file) {
  const buffer = fs.readFileSync(file);
  const relative = relativeToRoot(file, paths.root);
  const { text, encoding } = decode(buffer);
  const problems = [];

  if (encoding !== 'UTF-8') {
    problems.push({
      file: relative,
      line: 1,
      rule: 'text-encoding',
      message: `stored as ${encoding}; save it as UTF-8 without a BOM`,
    });
  } else if (!buffer.equals(Buffer.from(text, 'utf8'))) {
    problems.push({
      file: relative,
      line: 1,
      rule: 'text-encoding',
      message: 'not valid UTF-8 text',
    });
  }

  const bareNewline = text.search(/(^|[^\r])\n|\r(?!\n)/);
  if (bareNewline >= 0) {
    problems.push({
      file: relative,
      line: text.slice(0, bareNewline).split(/\r\n|\r|\n/).length,
      rule: 'line-endings',
      message: 'use CRLF line endings only',
    });
  }

  if (text.length > 0 && !text.endsWith('\n')) {
    problems.push({
      file: relative,
      line: text.split(/\r\n|\r|\n/).length,
      rule: 'final-newline',
      message: 'the file does not end with a newline',
    });
  }

  if (ASCII_ONLY_EXTENSIONS.has(path.extname(file).toLowerCase()) && /[^\x00-\x7F]/.test(text)) {
    problems.push({
      file: relative,
      line: 1,
      rule: 'ascii-resource',
      message: 'resource scripts must stay ASCII (rc.exe reads them as code page 1252)',
    });
  }

  return { file, relative, problems, buffer, normalized: encode(text) };
}

// Rewrite every file that is not in canonical form. Returns the files that
// changed so the caller can report them.
function normalize({ dryRun = false } = {}) {
  const changed = [];

  for (const file of listFiles()) {
    const result = inspect(file);
    if (result.buffer.equals(result.normalized)) {
      continue;
    }
    changed.push(result.relative);
    if (!dryRun) {
      fs.writeFileSync(file, result.normalized);
    }
  }

  return changed;
}

// Problems found across the whole repository, for `check`.
function check() {
  const files = listFiles();
  const problems = [];
  for (const file of files) {
    problems.push(...inspect(file).problems);
  }
  return { files: files.length, problems };
}

module.exports = { check, encode, inspect, listFiles, normalize };

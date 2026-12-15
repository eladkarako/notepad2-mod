'use strict';

const fs = require('fs');
const path = require('path');
const { run } = require('./exec');
const { writeIfChanged } = require('./fsx');
const logger = require('./logger');
const paths = require('./paths');

// The version is date based and lives in version.txt at the repository root.
// Format: YY.MM.DD (for example 26.12.15).
const VERSION_FILE = path.join(paths.root, 'version.txt');
const VERSION_RE = /^(\d{2})\.(\d{2})\.(\d{2})$/;

function today() {
  const now = new Date();
  const yy = String(now.getFullYear() % 100).padStart(2, '0');
  const mm = String(now.getMonth() + 1).padStart(2, '0');
  const dd = String(now.getDate()).padStart(2, '0');
  return `${yy}.${mm}.${dd}`;
}

// Read and validate version.txt. Creates it with today's date when missing so
// a fresh checkout still has a coherent version.
function readVersion() {
  let text;
  if (fs.existsSync(VERSION_FILE)) {
    text = fs.readFileSync(VERSION_FILE, 'utf8').trim();
  } else {
    text = today();
    fs.writeFileSync(VERSION_FILE, `${text}\r\n`, 'utf8');
    logger.ok(`version.txt created: ${text}`);
  }

  const match = VERSION_RE.exec(text);
  if (!match) {
    throw new Error(`version.txt must use the format YY.MM.DD, for example 26.12.15 (got "${text}")`);
  }

  const year = parseInt(match[1], 10);
  const month = parseInt(match[2], 10);
  const day = parseInt(match[3], 10);

  if (month < 1 || month > 12) {
    throw new Error(`version.txt has an invalid month: ${text}`);
  }
  if (day < 1 || day > 31) {
    throw new Error(`version.txt has an invalid day: ${text}`);
  }

  return { year, month, day, date: text };
}

async function gitHash() {
  const result = await run('git', ['rev-parse', '--short', 'HEAD'], { cwd: paths.root });
  return result.code === 0 && result.stdout.trim() ? result.stdout.trim() : '0000000';
}

// Regenerate src/VersionRev.h from version.txt. The file is git-ignored and
// only written when its content changes.
async function generate() {
  const version = readVersion();
  const hash = await gitHash();

  const lines = [
    `#define VERSION_MAJOR ${version.year}`,
    `#define VERSION_MINOR ${version.month}`,
    `#define VERSION_BUILD ${version.day}`,
    `#define VERSION_REV 0`,
    `#define VERSION_DATE L"${version.date}"`,
    `#define VERSION_HASH L"${hash}"`,
    `#define VERSION_REV_FULL L"${version.date}"`,
  ];
  const content = `${lines.join('\r\n')}\r\n`;

  const written = writeIfChanged(paths.versionRev, content);
  if (written) {
    logger.ok(`VersionRev.h updated: ${version.date} (${hash})`);
  } else {
    logger.dim(`VersionRev.h unchanged: ${version.date} (${hash})`);
  }

  return { ...version, hash };
}

module.exports = { generate, readVersion, VERSION_FILE };

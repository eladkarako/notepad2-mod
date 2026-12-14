'use strict';

const fs = require('fs');
const path = require('path');

function ensureDir(dir) {
  fs.mkdirSync(dir, { recursive: true });
}

function exists(target) {
  try {
    fs.accessSync(target);
    return true;
  } catch {
    return false;
  }
}

function readText(file) {
  return fs.readFileSync(file, 'utf8');
}

// Write a file only when the content differs. Returns true when written.
function writeIfChanged(file, content) {
  if (exists(file) && fs.readFileSync(file, 'utf8') === content) {
    return false;
  }
  ensureDir(path.dirname(file));
  fs.writeFileSync(file, content, 'utf8');
  return true;
}

function walk(dir, options = {}) {
  const results = [];
  const skipDirs = new Set(options.skipDirs || ['.git', 'bin', 'node_modules']);
  const extensions = options.extensions ? new Set(options.extensions) : null;

  function visit(current) {
    for (const entry of fs.readdirSync(current, { withFileTypes: true })) {
      if (entry.isDirectory()) {
        if (skipDirs.has(entry.name)) {
          continue;
        }
        visit(path.join(current, entry.name));
      } else if (entry.isFile()) {
        if (extensions && !extensions.has(path.extname(entry.name).toLowerCase())) {
          continue;
        }
        results.push(path.join(current, entry.name));
      }
    }
  }

  visit(dir);
  return results;
}

function relativeToRoot(file, root) {
  return path.relative(root, file).split(path.sep).join('/');
}

module.exports = { ensureDir, exists, readText, writeIfChanged, walk, relativeToRoot };

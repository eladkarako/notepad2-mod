'use strict';

const fs = require('fs');
const path = require('path');
const logger = require('./logger');
const paths = require('./paths');

// Lexers used by Notepad2. Any LINK_LEXER() in Scintilla's Catalogue.cxx that
// is not listed here gets commented out to keep the static binary small.
// This is the Node.js replacement for the old lexlink.js (JScript) helper.
const USED_LEXERS = [
  'lmAHK',
  'lmAsm',
  'lmAU3',
  'lmAVS',
  'lmBash',
  'lmBatch',
  'lmCmake',
  'lmCoffeeScript',
  'lmConf',
  'lmCPP',
  'lmCss',
  'lmDiff',
  'lmHTML',
  'lmInno',
  'lmLatex',
  'lmLua',
  'lmMake',
  'lmMarkdown',
  'lmNsis',
  'lmNull',
  'lmPascal',
  'lmPerl',
  'lmPowerShell',
  'lmProps',
  'lmPython',
  'lmRuby',
  'lmSQL',
  'lmTCL',
  'lmVB',
  'lmVBScript',
  'lmXML',
  'lmYAML',
  'lmVHDL',
];

function link({ write = true } = {}) {
  const catalogue = path.join(paths.scintilla, 'src', 'Catalogue.cxx');
  if (!fs.existsSync(catalogue)) {
    throw new Error(`Scintilla catalogue not found: ${catalogue}`);
  }

  const original = fs.readFileSync(catalogue, 'utf8');
  const allowed = new Set(USED_LEXERS);

  // First un-comment every LINK_LEXER so the operation is idempotent.
  const uncommented = original.replace(/^(\s*)\/\/(LINK_LEXER\()/gm, '$1$2');

  let enabled = 0;
  let disabled = 0;
  const result = uncommented.replace(/^(\s*)(LINK_LEXER\((\w+)\);)/gm, (match, indent, statement, name) => {
    if (allowed.has(name)) {
      enabled += 1;
      return `${indent}${statement}`;
    }
    disabled += 1;
    return `${indent}//${statement}`;
  });

  const changed = result !== original;
  if (write && changed) {
    fs.writeFileSync(catalogue, result, 'utf8');
  }

  logger.info(`Lexers enabled: ${enabled}, disabled: ${disabled}`);
  logger.info(changed ? (write ? 'Catalogue.cxx updated' : 'Catalogue.cxx would change') : 'Catalogue.cxx already up to date');
  return { enabled, disabled, changed };
}

module.exports = { link, USED_LEXERS };

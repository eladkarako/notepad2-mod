'use strict';

const path = require('path');

// lib/ -> tools/ -> resources/ -> repository root
const root = path.resolve(__dirname, '..', '..', '..');

const paths = {
  root,
  src: path.join(root, 'src'),
  scintilla: path.join(root, 'scintilla'),
  lexilla: path.join(root, 'lexilla'),
  mimalloc: path.join(root, 'mimalloc'),
  resources: path.join(root, 'resources'),
  tools: path.join(root, 'resources', 'tools'),
  tests: path.join(root, 'resources', 'tools', 'tests'),
  icons: path.join(root, 'resources', 'icons'),
  manifest: path.join(root, 'resources', 'manifest'),
  config: path.join(root, 'resources', 'config'),
  skills: path.join(root, 'resources', 'skills'),
  build: path.join(root, 'build'),
  bin: path.join(root, 'bin'),
  solution: path.join(root, 'build', 'Notepad2.sln'),
  versionRev: path.join(root, 'src', 'VersionRev.h'),
  versionHeader: path.join(root, 'src', 'Version.h'),
};

module.exports = paths;

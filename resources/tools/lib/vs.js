'use strict';

const fs = require('fs');
const path = require('path');
const { run } = require('./exec');
const { exists } = require('./fsx');
const logger = require('./logger');

const VSWHERE_ARGS = [
  '-latest',
  '-products',
  '*',
  '-requires',
  'Microsoft.VisualStudio.Component.VC.Tools.x86.x64',
  '-property',
  'installationPath',
];

function vswhereCandidates() {
  const candidates = [];
  if (process.env['ProgramFiles(x86)']) {
    candidates.push(path.join(process.env['ProgramFiles(x86)'], 'Microsoft Visual Studio', 'Installer', 'vswhere.exe'));
  }
  if (process.env.ProgramFiles) {
    candidates.push(path.join(process.env.ProgramFiles, 'Microsoft Visual Studio', 'Installer', 'vswhere.exe'));
  }
  return candidates.filter(exists);
}

function fallbackInstallations() {
  const roots = [
    process.env.ProgramFiles || 'C:\\Program Files',
    process.env['ProgramFiles(x86)'] || 'C:\\Program Files (x86)',
  ];
  const versions = ['18', '2022', '2019'];
  const editions = ['Enterprise', 'Professional', 'Community', 'BuildTools'];
  const found = [];
  for (const root of roots) {
    for (const version of versions) {
      for (const edition of editions) {
        const candidate = path.join(root, 'Microsoft Visual Studio', version, edition);
        if (exists(path.join(candidate, 'VC', 'Auxiliary', 'Build', 'vcvarsall.bat'))) {
          found.push(candidate);
        }
      }
    }
  }
  return found;
}

// Locate a Visual Studio installation. VS_INSTALL overrides discovery.
async function findVisualStudio() {
  if (process.env.VS_INSTALL) {
    if (!exists(process.env.VS_INSTALL)) {
      throw new Error(`VS_INSTALL points to a missing directory: ${process.env.VS_INSTALL}`);
    }
    return process.env.VS_INSTALL;
  }

  for (const vswhere of vswhereCandidates()) {
    const result = await run(vswhere, VSWHERE_ARGS);
    const installPath = result.stdout.split(/\r?\n/).map((s) => s.trim()).find(Boolean);
    if (result.code === 0 && installPath) {
      return installPath;
    }
  }

  const fallback = fallbackInstallations();
  if (fallback.length > 0) {
    return fallback[0];
  }

  throw new Error(
    'Visual Studio with the C++ toolset was not found. Install the "Desktop development with C++" workload or set VS_INSTALL.',
  );
}

function vcvarsallPath(installation) {
  return path.join(installation, 'VC', 'Auxiliary', 'Build', 'vcvarsall.bat');
}

function msbuildPath(installation) {
  const candidates = [
    path.join(installation, 'MSBuild', 'Current', 'Bin', 'MSBuild.exe'),
    path.join(installation, 'MSBuild', 'Current', 'Bin', 'amd64', 'MSBuild.exe'),
  ];
  return candidates.find(exists) || candidates[0];
}

function hostArchitecture() {
  switch (process.arch) {
    case 'x64':
      return 'amd64';
    case 'ia32':
      return 'x86';
    case 'arm64':
      return 'arm64';
    default:
      return 'x86';
  }
}

// Map a target architecture to a vcvarsall argument, cross-compiling when the
// host architecture differs from the target.
function vcvarsArgument(target) {
  const targets = { x86: 'x86', x64: 'amd64', arm64: 'arm64' };
  const resolved = targets[target];
  if (!resolved) {
    throw new Error(`Unsupported target architecture: ${target}`);
  }
  const host = hostArchitecture();
  return host === resolved ? host : `${host}_${resolved}`;
}

// MSBuild platform names differ from the short architecture names.
function msbuildPlatform(target) {
  const platforms = { x86: 'Win32', x64: 'x64', arm64: 'ARM64' };
  const resolved = platforms[target];
  if (!resolved) {
    throw new Error(`Unsupported target architecture: ${target}`);
  }
  return resolved;
}

async function describe() {
  const installation = await findVisualStudio();
  return {
    installation,
    vcvarsall: vcvarsallPath(installation),
    msbuild: msbuildPath(installation),
    exists: {
      vcvarsall: exists(vcvarsallPath(installation)),
      msbuild: exists(msbuildPath(installation)),
    },
  };
}

function logDescription(info) {
  logger.info(`Visual Studio : ${info.installation}`);
  logger.info(`vcvarsall.bat : ${info.vcvarsall}${info.exists.vcvarsall ? '' : ' (missing!)'}`);
  logger.info(`MSBuild.exe   : ${info.msbuild}${info.exists.msbuild ? '' : ' (missing!)'}`);
}

module.exports = {
  findVisualStudio,
  describe,
  logDescription,
  vcvarsallPath,
  msbuildPath,
  vcvarsArgument,
  msbuildPlatform,
  hostArchitecture,
};

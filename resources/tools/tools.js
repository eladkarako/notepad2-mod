#!/usr/bin/env node
'use strict';

// Central entry point for all project tooling.
// The thin .cmd wrappers in bin/ call this script with a subcommand.

const logger = require('./lib/logger');
const buildLib = require('./lib/build');
const checksLib = require('./lib/checks');
const versionLib = require('./lib/version');
const lexlinkLib = require('./lib/lexlink');
const testLib = require('./lib/test');
const textLib = require('./lib/text');
const vs = require('./lib/vs');
const paths = require('./lib/paths');

function parseBuildOptions(args) {
  const options = {
    target: 'Build',
    archs: buildLib.ALL_ARCHS.slice(),
    configs: ['Release'],
    verbose: false,
    skipVersion: false,
  };
  let configSpecified = false;

  for (const raw of args) {
    const token = String(raw);
    if (token === '--verbose' || token === '-v') {
      options.verbose = true;
      continue;
    }
    if (token === '--no-version') {
      options.skipVersion = true;
      continue;
    }

    const [flag, value] = token.replace(/^--?/, '').split('=');
    const lower = flag.toLowerCase();
    const arg = value === undefined ? null : value;

    if (lower === 'arch' || lower === 'archs' || lower === 'platform') {
      options.archs = buildLib.normalizeArch(arg || 'all');
    } else if (lower === 'config' || lower === 'configuration') {
      options.configs = buildLib.normalizeConfig(arg || 'release');
      configSpecified = true;
    } else if (lower === 'target' || lower === 't') {
      options.target = buildLib.normalizeTarget(arg || 'build');
    } else if (['x86', 'x64', 'arm64', 'all'].includes(lower)) {
      options.archs = buildLib.normalizeArch(lower);
    } else if (['debug', 'release', 'releasebaseline', 'baseline'].includes(lower)) {
      options.configs = buildLib.normalizeConfig(lower);
      configSpecified = true;
    } else if (['build', 'clean', 'rebuild'].includes(lower)) {
      options.target = buildLib.normalizeTarget(lower);
    } else {
      throw new Error(`Unknown build option: ${token}`);
    }
  }

  if (!configSpecified) {
    options.configs = (options.archs.length > 1 && options.archs.includes('x64'))
      ? ['Release', 'ReleaseBaseline']
      : ['Release'];
  }

  return options;
}

async function main(argv) {
  const [commandRaw, ...rest] = argv;
  const command = (commandRaw || 'help').toLowerCase();

  switch (command) {
    case 'build':
    case 'clean':
    case 'rebuild': {
      const options = parseBuildOptions(rest);
      if (command === 'clean') {
        options.target = 'Clean';
      } else if (command === 'rebuild') {
        options.target = 'Rebuild';
      }
      await buildLib.build(options);
      break;
    }

    case 'version': {
      await versionLib.generate();
      break;
    }

    case 'check':
    case 'lint': {
      const strict = rest.includes('--strict');
      const quiet = rest.includes('--quiet');
      checksLib.check({ strict, quiet });
      break;
    }

    case 'normalize': {
      const dryRun = rest.includes('--dry-run');
      const changed = textLib.normalize({ dryRun });
      if (changed.length === 0) {
        logger.ok('All text files are UTF-8 without a BOM with CRLF line endings.');
        break;
      }
      for (const file of changed) {
        logger.info(`${dryRun ? 'would fix' : 'fixed'} ${file}`);
      }
      logger.ok(`${changed.length} file(s) ${dryRun ? 'would be normalized' : 'normalized'}`);
      break;
    }

    case 'lexlink': {
      const checkOnly = rest.includes('--check');
      lexlinkLib.link({ write: !checkOnly });
      break;
    }

    case 'test': {
      const only = rest.find((token) => !token.startsWith('-')) || null;
      await testLib.test({ only });
      break;
    }

    case 'info': {
      logger.step('Environment');
      logger.info(`Node.js   : ${process.version} (${process.arch})`);
      logger.info(`Repository: ${paths.root}`);
      logger.info(`Solution  : ${paths.solution}`);
      const info = await vs.describe();
      vs.logDescription(info);
      break;
    }

    case 'help':
    case '--help':
    case '-h':
      printHelp();
      break;

    default:
      logger.error(`Unknown command: ${commandRaw}`);
      printHelp();
      process.exitCode = 2;
  }
}

function printHelp() {
  const lines = [
    '',
    'Notepad2-mod tooling',
    '',
    'Usage: node tools.js <command> [options]',
    '',
    'Commands:',
    '  build    [arch] [config] [target]   Build the solution (default: Release x86/x64/ARM64 + x64 baseline)',
    '  clean    [arch] [config]            Clean build outputs',
    '  rebuild  [arch] [config]            Clean then build',
    '  version                             Generate src/VersionRev.h from git',
    '  check                               Static code-quality scan (use --strict)',
    '  normalize [--dry-run]               Rewrite own text files as UTF-8 without BOM, CRLF',
    '  lexlink                             Enable only the lexers Notepad2 uses',
    '  test [name]                         Compile and run the C tests in tests/',
    '  info                                Show toolchain/environment information',
    '  help                                Show this help',
    '',
    'Architectures: x86, x64, arm64, all',
    'Configurations: Debug, Release, ReleaseBaseline (x64), all',
    'Targets: build, clean, rebuild',
    '',
    'Examples:',
    '  node tools.js build x64 release',
    '  node tools.js build x64 releasebaseline',
    '  node tools.js build --arch=all --config=release --verbose',
    '  node tools.js clean --arch=x86',
    '  node tools.js test',
    '  node tools.js test path-helper-files',
    '',
  ];
  console.log(lines.join('\n'));
}

main(process.argv.slice(2)).catch((error) => {
  logger.error(error.message);
  if (process.env.TOOLS_DEBUG) {
    console.error(error.stack);
  }
  process.exitCode = 1;
});

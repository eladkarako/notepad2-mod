'use strict';

const { runShell } = require('./exec');
const logger = require('./logger');
const paths = require('./paths');
const vs = require('./vs');
const version = require('./version');

const ALL_ARCHS = ['x86', 'x64', 'arm64'];
const ALL_CONFIGS = ['Debug', 'Release', 'ReleaseBaseline'];

function normalizeArch(value) {
  const key = String(value).toLowerCase();
  if (key === 'all') {
    return ALL_ARCHS.slice();
  }
  if (ALL_ARCHS.includes(key)) {
    return [key];
  }
  throw new Error(`Unknown architecture "${value}" (expected x86, x64, arm64 or all)`);
}

function normalizeConfig(value) {
  const raw = String(value).toLowerCase();
  if (raw === 'all') {
    return ALL_CONFIGS.slice();
  }
  const key = (raw === 'baseline' || raw === 'release-baseline') ? 'releasebaseline' : raw;
  const match = ALL_CONFIGS.find((config) => config.toLowerCase() === key);
  if (!match) {
    throw new Error(`Unknown configuration "${value}" (expected Debug, Release, ReleaseBaseline or all)`);
  }
  return [match];
}

function normalizeTarget(value) {
  const key = String(value).toLowerCase();
  const map = { build: 'Build', clean: 'Clean', rebuild: 'Rebuild' };
  if (!map[key]) {
    throw new Error(`Unknown target "${value}" (expected Build, Clean or Rebuild)`);
  }
  return map[key];
}

async function build({ target = 'Build', archs = ALL_ARCHS, configs = ['Release'], verbose = false, skipVersion = false }) {
  if (!skipVersion && target !== 'Clean') {
    logger.step('Generating version information');
    await version.generate();
  }

  const info = await vs.describe();
  vs.logDescription(info);
  if (!info.exists.vcvarsall || !info.exists.msbuild) {
    throw new Error('Visual Studio build tools are incomplete');
  }

  const results = [];

  for (const config of configs) {
    for (const arch of archs) {
      if (config === 'ReleaseBaseline' && arch !== 'x64') {
        if (archs.includes('x64')) {
          continue;
        }
        throw new Error('ReleaseBaseline is only available for x64');
      }
      const platform = vs.msbuildPlatform(arch);
      const vcvars = vs.vcvarsArgument(arch);
      const verbosity = verbose ? 'normal' : 'minimal';

      logger.step(`${target} ${config}|${platform} (vcvarsall ${vcvars})`);

      const commandLine =
        `call "${info.vcvarsall}" ${vcvars} >nul && ` +
        `"${info.msbuild}" "${paths.solution}" ` +
        `/nologo /m /nr:false /t:${target} ` +
        `/p:Configuration=${config} /p:Platform=${platform} ` +
        `/v:${verbosity}`;

      const result = await runShell(commandLine, { cwd: paths.root, inherit: true });
      results.push({ config, arch, code: result.code });

      if (result.code !== 0) {
        logger.error(`${target} failed for ${config}|${platform}`);
      } else {
        logger.ok(`${target} succeeded for ${config}|${platform}`);
      }
    }
  }

  const failed = results.filter((result) => result.code !== 0);
  if (failed.length > 0) {
    throw new Error(`${failed.length} build target(s) failed`);
  }

  logger.ok(`All ${results.length} target(s) completed`);
  return results;
}

module.exports = {
  build,
  normalizeArch,
  normalizeConfig,
  normalizeTarget,
  ALL_ARCHS,
  ALL_CONFIGS,
};

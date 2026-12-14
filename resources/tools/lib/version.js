'use strict';

const fs = require('fs');
const { run } = require('./exec');
const { writeIfChanged } = require('./fsx');
const logger = require('./logger');
const paths = require('./paths');

// Last SVN revision before the project moved to git. Kept for version
// continuity; the generated revision is this value plus the git commit count.
const SVN_REV = 760;
const SVN_HASH = '0cd53aab71b006820233224bbf14c2b18b2caca6';

async function git(args) {
  const result = await run('git', args, { cwd: paths.root });
  return {
    ok: result.code === 0,
    code: result.code,
    out: result.stdout.trim(),
  };
}

// Recreate the version information that used to be produced by version.sh.
// Writes src/VersionRev.h (git-ignored) only when it changed.
async function generate() {
  let hash = '0000000';
  let revision = 0;
  let branch = '';
  let mergeBase = '';
  let dirty = false;

  const gitDir = await git(['rev-parse', '--git-dir']);
  if (gitDir.ok) {
    branch = (await git(['symbolic-ref', '-q', 'HEAD'])).out.replace(/^refs\/heads\//, '');
    hash = (await git(['rev-parse', '--short', 'HEAD'])).out || hash;

    const count = await git(['rev-list', '--count', `${SVN_HASH}..HEAD`]);
    revision = SVN_REV + (count.ok ? parseInt(count.out, 10) || 0 : 0);

    dirty = !(await git(['diff-index', '--quiet', 'HEAD'])).ok;

    if (branch && branch !== 'master') {
      const hasMaster = await git(['show-ref', '--verify', '--quiet', 'refs/heads/master']);
      if (hasMaster.ok) {
        const base = (await git(['merge-base', 'master', 'HEAD'])).out;
        if (base) {
          const baseCount = await git(['rev-list', '--count', `${SVN_HASH}..${base}`]);
          const baseRevision = SVN_REV + (baseCount.ok ? parseInt(baseCount.out, 10) || 0 : 0);
          mergeBase = ` (master@${String(baseRevision).slice(0, 7)})`;
        }
      }
    }
  }

  let suffix = '';
  if (branch && branch !== 'master') {
    suffix = ` (${branch})${mergeBase}`;
  }

  const full = `_T("${revision} (${hash})${suffix}")`;
  let content = '';
  if (branch && branch !== 'master') {
    content += `#define BRANCH _T("${branch}")\n`;
  }
  content += `#define VERSION_HASH _T("${hash}")\n`;
  content += `#define VERSION_REV ${revision}\n`;
  content += `#define VERSION_REV_FULL ${full}\n`;

  const written = writeIfChanged(paths.versionRev, content);

  if (written) {
    logger.ok(`VersionRev.h updated: r${revision} (${hash})`);
  } else {
    logger.dim(`VersionRev.h unchanged: r${revision} (${hash})`);
  }
  if (dirty) {
    logger.warn('working tree has local modifications');
  }

  return { hash, revision, branch, dirty };
}

module.exports = { generate };

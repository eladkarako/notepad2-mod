'use strict';

const { spawn } = require('child_process');

// Run an executable without a shell. Resolves with { code, stdout, stderr }.
// When options.inherit is true the child writes directly to the parent console.
function run(command, args, options = {}) {
  return new Promise((resolve, reject) => {
    const inherit = Boolean(options.inherit);
    const child = spawn(command, args, {
      cwd: options.cwd,
      env: options.env || process.env,
      stdio: inherit ? 'inherit' : ['ignore', 'pipe', 'pipe'],
      windowsHide: true,
      shell: false,
      // cmd.exe does not understand the backslash-escaped quotes that Node
      // inserts for normal argv quoting, so shell command lines are passed
      // verbatim.
      windowsVerbatimArguments: Boolean(options.verbatim),
    });

    let stdout = '';
    let stderr = '';

    if (!inherit) {
      child.stdout.on('data', (chunk) => {
        stdout += chunk;
        if (options.echo) {
          process.stdout.write(chunk);
        }
      });
      child.stderr.on('data', (chunk) => {
        stderr += chunk;
        if (options.echo) {
          process.stderr.write(chunk);
        }
      });
    }

    child.on('error', reject);
    child.on('close', (code) => resolve({ code, stdout, stderr }));
  });
}

// Run a command line through cmd.exe. Needed for batch files such as
// vcvarsall.bat and for chained commands using &&.
function runShell(commandLine, options = {}) {
  return run('cmd.exe', ['/d', '/s', '/c', commandLine], { ...options, verbatim: true });
}

module.exports = { run, runShell };

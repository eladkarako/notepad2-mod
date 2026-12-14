'use strict';

// Tiny dependency-free console logger with optional ANSI colour.
// Colour is disabled when output is redirected or NO_COLOR is set.

const COLORS = {
  reset: 0,
  red: 31,
  green: 32,
  yellow: 33,
  blue: 34,
  magenta: 35,
  cyan: 36,
  gray: 90,
  white: 97,
};

const useColor = Boolean(process.stdout.isTTY) && !process.env.NO_COLOR;

function paint(name, text) {
  if (!useColor) {
    return text;
  }
  const code = COLORS[name] || COLORS.reset;
  return `\u001b[${code}m${text}\u001b[0m`;
}

function format(prefix, colorName, args) {
  return [paint(colorName, prefix), ...args].join(' ');
}

const logger = {
  raw(...args) {
    console.log(...args);
  },
  info(...args) {
    console.log(format('[info]', 'cyan', args));
  },
  ok(...args) {
    console.log(format('[ ok ]', 'green', args));
  },
  warn(...args) {
    console.warn(format('[warn]', 'yellow', args));
  },
  error(...args) {
    console.error(format('[fail]', 'red', args));
  },
  step(...args) {
    console.log(format('==>', 'magenta', args));
  },
  dim(...args) {
    console.log(paint('gray', args.join(' ')));
  },
  plain(text) {
    return paint('gray', text);
  },
};

module.exports = logger;

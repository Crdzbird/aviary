'use strict';

const CODES = [
  'AVIARY_OK', 'AVIARY_FAILED', 'AVIARY_GENESIS_SEALED', 'AVIARY_BAD_INPUT', 'AVIARY_NOT_FOUND', 'AVIARY_NO_MEMORY',
];

/** A failure the engine reported. code says which kind, message why. */
class AviaryError extends Error {
  constructor(message, code = 'AVIARY_FAILED') {
    super(message);
    this.name = 'AviaryError';
    this.code = code;
  }
}

let engine = null;

/** Names the loaded engine's functions that say why a call failed. */
function attach(functions) { engine = functions; }

function lastCode() {
  const status = engine ? engine.lastStatus() : 0;
  return status === 0 ? 'AVIARY_FAILED' : CODES[status] ?? 'AVIARY_FAILED';
}

/** Why the engine call just made failed, as an error about what. */
function failure(what) {
  const code = lastCode();
  const reason = engine ? engine.lastError() : '';
  return new AviaryError(reason ? `${what}: ${reason}` : `${what} failed`, code);
}

module.exports = { AviaryError, attach, failure, lastCode };

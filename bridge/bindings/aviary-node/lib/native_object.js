'use strict';
const koffi = require('koffi');
const { failure } = require('./failure.js');

/** Frees a native object and then the callbacks it could still have called. */
function release(life) {
  if (!life.pointer) return;
  const pointer = life.pointer;
  life.pointer = null;
  life.free(pointer);
  for (const callback of life.callbacks.values()) koffi.unregister(callback);
  life.callbacks.clear();
}

const collected = new FinalizationRegistry(release);

/** Reports what a callback threw; an exception must not cross the engine. */
function callbackFailed(error) {
  process.emitWarning(error instanceof Error ? error : new Error(String(error)));
}

function own(object, type, pointer, what) {
  if (!pointer) throw failure(what);
  object._life = { pointer, free: type._free, callbacks: new Map() };
  collected.register(object, object._life, object._life);
}

/**
 * An object the engine allocated. A subclass names the engine function that
 * frees it in its static _free. free() releases it once, and an object that
 * is garbage collected without free() is released then. A call on a freed
 * object passes a null handle, which the engine answers with an error or zero.
 */
class NativeObject {
  /** Owns pointer, or throws the engine's reason when it returned none for what. */
  constructor(pointer, what) { own(this, new.target, pointer, what); }

  /** An instance of this class around a pointer its constructor did not make. */
  static _adopt(pointer, what) {
    const object = Object.create(this.prototype);
    own(object, this, pointer, what);
    return object;
  }

  get _h() { return this._life.pointer; }

  /**
   * Installs listener as the callback of one slot, or removes it when null.
   * set(handle, callback, context) is the engine function of the slot.
   */
  _listen(slot, set, prototype, listener) {
    const { pointer, callbacks } = this._life;
    if (!pointer) return;
    const previous = callbacks.get(slot);
    const next = listener ? koffi.register(listener, koffi.pointer(prototype)) : null;
    set(pointer, next, null);
    if (next) callbacks.set(slot, next); else callbacks.delete(slot);
    if (previous) koffi.unregister(previous);
  }

  /** Releases the native object. Calling it again does nothing. */
  free() {
    collected.unregister(this._life);
    release(this._life);
  }
}

module.exports = { NativeObject, callbackFailed };

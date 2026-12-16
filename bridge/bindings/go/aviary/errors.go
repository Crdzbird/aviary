package aviary

/*
#include "aviary_c.h"
*/
import "C"

import (
	"errors"
	"fmt"
	"runtime"
)

// Errors the engine reports can be told apart with errors.Is. Any other
// failure is an [Error] with none of these in its chain.
var (
	// ErrBadInput: malformed input, such as a wrong length or a bad encoding.
	ErrBadInput = errors.New("aviary: bad input")
	// ErrNotFound: the record, account, block or peer asked for does not exist.
	ErrNotFound = errors.New("aviary: not found")
	// ErrNoMemory: the engine ran out of memory.
	ErrNoMemory = errors.New("aviary: out of memory")
	// ErrGenesisSealed: a block was produced, so genesis credits are no longer
	// valid; fund accounts with transfers instead.
	ErrGenesisSealed = errors.New("aviary: genesis is sealed (a block was produced); fund accounts with transfers")
)

// Error is a failure the engine reported, with its reason.
type Error struct {
	Message string
	kind    error
}

func (e *Error) Error() string { return e.Message }

// Unwrap returns the kind of failure, or nil when the engine gave none.
func (e *Error) Unwrap() error { return e.kind }

// pin keeps the goroutine on its thread until the returned function runs. The
// engine remembers why a call failed per thread.
func pin() func() {
	runtime.LockOSThread()
	return runtime.UnlockOSThread
}

func lastKind() error {
	switch C.aviary_last_status() {
	case C.AVIARY_ERR_GENESIS_SEALED:
		return ErrGenesisSealed
	case C.AVIARY_ERR_BAD_INPUT:
		return ErrBadInput
	case C.AVIARY_ERR_NOT_FOUND:
		return ErrNotFound
	case C.AVIARY_ERR_NO_MEMORY:
		return ErrNoMemory
	default:
		return nil
	}
}

// lastError is why the call just made on this pinned thread failed.
func lastError(what string) error {
	kind := lastKind()
	if reason := C.GoString(C.aviary_last_error()); reason != "" {
		return &Error{Message: fmt.Sprintf("%s: %s", what, reason), kind: kind}
	}
	return &Error{Message: what + " failed", kind: kind}
}

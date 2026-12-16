package aviary;

import java.lang.foreign.Arena;
import java.lang.foreign.MemorySegment;

/**
 * An object the engine allocated, freed exactly once. Its pointer belongs to a
 * scope of its own: once closed, any call that still passes it throws
 * IllegalStateException, and closing during a call on another thread does too.
 */
final class NativeHandle implements AutoCloseable {
    private final Arena scope = Arena.ofShared();
    private final MemorySegment pointer;

    NativeHandle(MemorySegment raw, NativeFunction free) {
        pointer = raw.reinterpret(scope, address -> {
            try { free.invoke(address); } catch (Throwable t) { throw new IllegalStateException("native free failed", t); }
        });
    }

    MemorySegment pointer() { return pointer; }

    boolean isOpen() { return scope.scope().isAlive(); }

    @Override public void close() {
        if (isOpen()) scope.close();
    }
}

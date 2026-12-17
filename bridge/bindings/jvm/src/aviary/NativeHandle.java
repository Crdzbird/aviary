package aviary;

import java.util.concurrent.atomic.AtomicInteger;

/**
 * An object the engine allocated, freed exactly once. A call that uses it after
 * that throws IllegalStateException, and so does closing it during a call,
 * whether from another thread or from one of its own callbacks.
 */
final class NativeHandle implements AutoCloseable {
    private static final int CLOSED = -1;

    private final AtomicInteger calls = new AtomicInteger();
    private final long address;
    private final NativeFunction free;

    NativeHandle(long address, NativeFunction free) {
        this.address = address;
        this.free = free;
    }

    /** The object's address, which stays valid until {@link #release}. */
    long acquire() {
        int current = calls.get();
        while (current != CLOSED) {
            if (calls.compareAndSet(current, current + 1)) return address;
            current = calls.get();
        }
        throw new IllegalStateException("already closed");
    }

    void release() { calls.decrementAndGet(); }

    boolean isOpen() { return calls.get() != CLOSED; }

    @Override public void close() {
        if (!calls.compareAndSet(0, CLOSED)) {
            if (isOpen()) throw new IllegalStateException("closed during a call");
            return;
        }
        try {
            free.invoke(address);
        } catch (Throwable t) {
            throw new IllegalStateException("native free failed", t);
        }
    }
}

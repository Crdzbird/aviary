package aviary;

import java.nio.charset.StandardCharsets;
import java.util.Map;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.atomic.AtomicLong;
import java.util.function.Consumer;

/**
 * Where calls from the engine arrive. The context the engine passes back is the
 * key a listener was registered under. An exception that left one of these
 * methods would end the process, so it goes to the thread's handler and the
 * engine sees a refusal.
 */
final class Callbacks {
    private Callbacks() {}

    /** What a chain family reports to and asks from its owner. */
    interface Family {
        void finalized(long chainId, byte[] block);
        byte[] transactions(long chainId, long timestamp);
    }

    private static final Map<Long, Object> LISTENERS = new ConcurrentHashMap<>();
    private static final AtomicLong NEXT = new AtomicLong(1);

    /** Registers a listener and returns the context to pass to the engine. */
    static long register(Object listener) {
        long context = NEXT.getAndIncrement();
        LISTENERS.put(context, listener);
        return context;
    }

    static void remove(long context) { LISTENERS.remove(context); }

    @SuppressWarnings("unchecked")
    static void event(long context, byte[] json) {
        if (!(LISTENERS.get(context) instanceof Consumer<?> listener)) return;
        try {
            ((Consumer<String>) listener).accept(new String(json, StandardCharsets.UTF_8));
        } catch (Throwable t) {
            failed(t);
        }
    }

    static void finalized(long context, long chainId, byte[] block) {
        if (!(LISTENERS.get(context) instanceof Family family)) return;
        try { family.finalized(chainId, block); } catch (Throwable t) { failed(t); }
    }

    /** The encoded transactions of the next block, or null for none. */
    static byte[] transactions(long context, long chainId, long timestamp) {
        if (!(LISTENERS.get(context) instanceof Family family)) return null;
        try { return family.transactions(chainId, timestamp); } catch (Throwable t) { failed(t); return null; }
    }

    /** The justification of a block, or null to refuse it. */
    static byte[] justify(long context, byte[] block) {
        if (!(LISTENERS.get(context) instanceof Aviary.ForeignEngine engine)) return null;
        try { return engine.justify(block); } catch (Throwable t) { failed(t); return null; }
    }

    static boolean verify(long context, byte[] block, byte[] justification) {
        if (!(LISTENERS.get(context) instanceof Aviary.ForeignEngine engine)) return false;
        try { return engine.verify(block, justification); } catch (Throwable t) { failed(t); return false; }
    }

    static int proposer(long context, long height, int validators) {
        if (!(LISTENERS.get(context) instanceof Aviary.ForeignProposer policy)) return 0;
        try { return policy.propose(height, validators); } catch (Throwable t) { failed(t); return 0; }
    }

    private static void failed(Throwable error) {
        Thread thread = Thread.currentThread();
        try { thread.getUncaughtExceptionHandler().uncaughtException(thread, error); } catch (Throwable ignored) {}
    }
}

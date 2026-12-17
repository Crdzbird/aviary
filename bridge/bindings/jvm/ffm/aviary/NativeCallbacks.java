package aviary;

import java.lang.foreign.Arena;
import java.lang.foreign.FunctionDescriptor;
import java.lang.foreign.Linker;
import java.lang.foreign.MemorySegment;
import java.lang.invoke.MethodHandles;
import java.util.EnumMap;
import java.util.Map;

import static java.lang.foreign.ValueLayout.ADDRESS;
import static java.lang.foreign.ValueLayout.JAVA_BYTE;
import static java.lang.foreign.ValueLayout.JAVA_INT;
import static java.lang.foreign.ValueLayout.JAVA_LONG;

/**
 * The C function pointers of {@link Callbacks}, one per kind for the life of
 * the process: the context argument tells listeners apart.
 */
final class NativeCallbacks {
    private NativeCallbacks() {}

    private static final Map<Callback, MemorySegment> POINTERS = new EnumMap<>(Map.of(
            Callback.EVENT, stub("event", FunctionDescriptor.ofVoid(ADDRESS, ADDRESS, JAVA_LONG)),
            Callback.FINALIZED, stub("finalized", FunctionDescriptor.ofVoid(ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG)),
            Callback.TRANSACTIONS, stub("transactions",
                    FunctionDescriptor.of(JAVA_INT, ADDRESS, JAVA_LONG, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS)),
            Callback.JUSTIFY, stub("justify",
                    FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS)),
            Callback.VERIFY, stub("verify", FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG)),
            Callback.PROPOSER, stub("proposer", FunctionDescriptor.of(JAVA_INT, ADDRESS, JAVA_LONG, JAVA_INT))));

    static MemorySegment pointer(Callback callback) { return POINTERS.get(callback); }

    private static MemorySegment stub(String name, FunctionDescriptor type) {
        try {
            var method = MethodHandles.lookup().findStatic(NativeCallbacks.class, name, type.toMethodType());
            return Linker.nativeLinker().upcallStub(method, type, Arena.global());
        } catch (ReflectiveOperationException e) {
            throw new IllegalStateException(e);
        }
    }

    private static void event(MemorySegment context, MemorySegment json, long length) {
        Callbacks.event(context.address(), bytes(json, length));
    }

    private static void finalized(MemorySegment context, long chainId, MemorySegment block, long length) {
        Callbacks.finalized(context.address(), chainId, bytes(block, length));
    }

    private static int transactions(MemorySegment context, long chainId, long timestamp,
                                    MemorySegment out, long capacity, MemorySegment outLength) {
        return answer(Callbacks.transactions(context.address(), chainId, timestamp), out, capacity, outLength);
    }

    private static int justify(MemorySegment context, MemorySegment block, long length,
                               MemorySegment out, long capacity, MemorySegment outLength) {
        return answer(Callbacks.justify(context.address(), bytes(block, length)), out, capacity, outLength);
    }

    private static int verify(MemorySegment context, MemorySegment block, long length,
                              MemorySegment justification, long justificationLength) {
        return Callbacks.verify(context.address(), bytes(block, length), bytes(justification, justificationLength)) ? 1 : 0;
    }

    private static int proposer(MemorySegment context, long height, int validators) {
        return Callbacks.proposer(context.address(), height, validators);
    }

    private static byte[] bytes(MemorySegment data, long length) {
        return length == 0 ? new byte[0] : data.reinterpret(length).toArray(JAVA_BYTE);
    }

    /** Writes an answer into the engine's buffer; 0 refuses. */
    private static int answer(byte[] value, MemorySegment out, long capacity, MemorySegment outLength) {
        if (value == null || value.length > capacity) return 0;
        MemorySegment.copy(value, 0, out.reinterpret(capacity), JAVA_BYTE, 0, value.length);
        outLength.reinterpret(Long.BYTES).set(JAVA_LONG, 0, value.length);
        return 1;
    }
}

package aviary;

import java.lang.foreign.Arena;
import java.lang.foreign.FunctionDescriptor;
import java.lang.foreign.Linker;
import java.lang.foreign.MemoryLayout;
import java.lang.foreign.MemorySegment;
import java.lang.foreign.SegmentAllocator;
import java.lang.foreign.SymbolLookup;
import java.lang.invoke.MethodHandle;
import java.lang.invoke.MethodType;
import java.nio.charset.StandardCharsets;

import static java.lang.foreign.ValueLayout.ADDRESS;
import static java.lang.foreign.ValueLayout.JAVA_BYTE;
import static java.lang.foreign.ValueLayout.JAVA_LONG;
import static java.lang.foreign.ValueLayout.JAVA_SHORT;

/**
 * One function of the engine, called with Java values. Arrays and strings are
 * copied to native memory for the length of the call, then wiped and released,
 * because they may hold keys or passphrases. A function that returns an
 * AviaryBufferResult yields its bytes, or throws with the engine's message.
 */
final class NativeFunction {
    static final MemoryLayout BUFFER = MemoryLayout.structLayout(ADDRESS.withName("data"), JAVA_LONG.withName("len"));
    static final MemoryLayout RESULT = MemoryLayout.structLayout(BUFFER.withName("buf"), ADDRESS.withName("error"));
    private static final long ERROR_OFFSET = BUFFER.byteSize();

    private final MethodHandle target;
    private final boolean returnsBuffer;
    private final Releases releases;

    /** The engine functions that release what a result holds. */
    record Releases(MethodHandle buffer, MethodHandle text) {
        static Releases of(Linker linker, SymbolLookup engine) {
            FunctionDescriptor free = FunctionDescriptor.ofVoid(ADDRESS);
            return new Releases(linker.downcallHandle(find(engine, "aviary_buffer_free"), free),
                                linker.downcallHandle(find(engine, "aviary_str_free"), free));
        }
    }

    NativeFunction(Linker linker, SymbolLookup engine, Releases releases, String name, FunctionDescriptor type) {
        MethodHandle raw = linker.downcallHandle(find(engine, name), type);
        int count = raw.type().parameterCount();
        this.target = raw.asType(MethodType.genericMethodType(count)).asSpreader(Object[].class, count);
        this.returnsBuffer = type.returnLayout().filter(RESULT::equals).isPresent();
        this.releases = releases;
    }

    private static MemorySegment find(SymbolLookup engine, String name) {
        return engine.find(name).orElseThrow(() -> new IllegalStateException("symbol not found: " + name));
    }

    Object invoke(Object... arguments) throws Throwable {
        try (Arena call = Arena.ofConfined()) {
            int shift = returnsBuffer ? 1 : 0;
            Object[] values = new Object[arguments.length + shift];
            if (returnsBuffer) values[0] = (SegmentAllocator) call;
            for (int i = 0; i < arguments.length; i++) values[i + shift] = marshal(call, arguments[i]);
            try {
                Object result = (Object) target.invokeExact(values);
                return returnsBuffer ? take((MemorySegment) result) : result;
            } finally {
                for (int i = 0; i < arguments.length; i++)
                    if (values[i + shift] != arguments[i]) ((MemorySegment) values[i + shift]).fill((byte) 0);
            }
        }
    }

    private static Object marshal(Arena call, Object value) {
        return switch (value) {
            case byte[] bytes -> bytes.length == 0 ? call.allocate(1) : call.allocateFrom(JAVA_BYTE, bytes);
            case short[] shorts -> shorts.length == 0 ? call.allocate(JAVA_SHORT) : call.allocateFrom(JAVA_SHORT, shorts);
            case long[] longs -> longs.length == 0 ? call.allocate(JAVA_LONG) : call.allocateFrom(JAVA_LONG, longs);
            case String text -> call.allocateFrom(text);
            default -> value;
        };
    }

    private byte[] take(MemorySegment result) throws Throwable {
        MemorySegment data = result.get(ADDRESS, 0);
        long length = result.get(JAVA_LONG, ADDRESS.byteSize());
        MemorySegment error = result.get(ADDRESS, ERROR_OFFSET);
        boolean empty = data.address() == 0 || length == 0;
        if (empty && error.address() != 0) {
            String message = error.reinterpret(Long.MAX_VALUE).getString(0, StandardCharsets.UTF_8);
            releases.text().invokeExact(error);
            throw new RuntimeException(message);
        }
        try {
            return empty ? new byte[0] : data.reinterpret(length).toArray(JAVA_BYTE);
        } finally {
            releases.buffer().invokeExact(result.asSlice(0, BUFFER));
        }
    }
}

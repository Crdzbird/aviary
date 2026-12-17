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
import java.util.Arrays;

import static java.lang.foreign.ValueLayout.ADDRESS;
import static java.lang.foreign.ValueLayout.JAVA_BYTE;
import static java.lang.foreign.ValueLayout.JAVA_INT;
import static java.lang.foreign.ValueLayout.JAVA_LONG;
import static java.lang.foreign.ValueLayout.JAVA_SHORT;

/** Binds the engine's functions with the Java Foreign Function and Memory API. */
final class NativeBinding implements NativeCall {
    private static final MemoryLayout BUFFER = MemoryLayout.structLayout(ADDRESS.withName("data"), JAVA_LONG.withName("len"));
    private static final MemoryLayout RESULT = MemoryLayout.structLayout(BUFFER.withName("buf"), ADDRESS.withName("error"));
    private static final Linker LINKER = Linker.nativeLinker();
    private static final SymbolLookup ENGINE = SymbolLookup.libraryLookup(NativeLoader.resolve(), Arena.global());
    private static final MethodHandle FREE_BUFFER = find("aviary_buffer_free", FunctionDescriptor.ofVoid(ADDRESS));
    private static final MethodHandle FREE_TEXT = find("aviary_str_free", FunctionDescriptor.ofVoid(ADDRESS));

    private final MethodHandle target;
    private final NativeType result;
    private final NativeType[] parameters;

    private NativeBinding(String name, NativeType result, NativeType[] parameters) {
        MemoryLayout[] layouts = Arrays.stream(parameters).map(NativeBinding::layout).toArray(MemoryLayout[]::new);
        MethodHandle raw = find(name, result == NativeType.VOID
                ? FunctionDescriptor.ofVoid(layouts) : FunctionDescriptor.of(layout(result), layouts));
        int count = raw.type().parameterCount();
        this.target = raw.asType(MethodType.genericMethodType(count)).asSpreader(Object[].class, count);
        this.result = result;
        this.parameters = parameters.clone();
    }

    static NativeCall bind(String name, NativeType result, NativeType... parameters) {
        return new NativeBinding(name, result, parameters);
    }

    private static MethodHandle find(String name, FunctionDescriptor type) {
        MemorySegment symbol = ENGINE.find(name).orElseThrow(() -> new IllegalStateException("symbol not found: " + name));
        return LINKER.downcallHandle(symbol, type);
    }

    private static MemoryLayout layout(NativeType type) {
        return switch (type) {
            case BYTE -> JAVA_BYTE;
            case SHORT -> JAVA_SHORT;
            case INT -> JAVA_INT;
            case LONG -> JAVA_LONG;
            case ADDRESS, TEXT -> ADDRESS;
            case BUFFER -> RESULT;
            case VOID -> throw new IllegalArgumentException("void has no layout");
        };
    }

    @Override public Object call(Object[] arguments) throws Throwable {
        int shift = result == NativeType.BUFFER ? 1 : 0;
        Object[] values = new Object[arguments.length + shift];
        MemorySegment[] copies = new MemorySegment[arguments.length];
        try (Arena call = Arena.ofConfined()) {
            if (shift == 1) values[0] = (SegmentAllocator) call;
            for (int i = 0; i < arguments.length; i++) {
                copies[i] = copyIn(call, arguments[i] instanceof NativeOut out ? out.array() : arguments[i]);
                values[i + shift] = copies[i] != null ? copies[i] : scalar(arguments[i], parameters[i]);
            }
            try {
                return unmarshal((Object) target.invokeExact(values));
            } finally {
                for (int i = 0; i < arguments.length; i++) finish(arguments[i], copies[i]);
            }
        }
    }

    /** Native memory with the array's elements, or null when value is not an array. */
    private static MemorySegment copyIn(Arena call, Object value) {
        if (value instanceof byte[] bytes)
            return bytes.length == 0 ? call.allocate(1) : call.allocateFrom(JAVA_BYTE, bytes);
        if (value instanceof short[] shorts)
            return shorts.length == 0 ? call.allocate(JAVA_SHORT) : call.allocateFrom(JAVA_SHORT, shorts);
        if (value instanceof int[] ints)
            return ints.length == 0 ? call.allocate(JAVA_INT) : call.allocateFrom(JAVA_INT, ints);
        if (value instanceof long[] longs)
            return longs.length == 0 ? call.allocate(JAVA_LONG) : call.allocateFrom(JAVA_LONG, longs);
        return null;
    }

    private static Object scalar(Object value, NativeType type) {
        if (type != NativeType.ADDRESS) return value;
        if (value == null) return MemorySegment.NULL;
        if (value instanceof Long address) return MemorySegment.ofAddress(address);
        if (value instanceof Callback callback) return NativeCallbacks.pointer(callback);
        throw new IllegalArgumentException("not a pointer: " + value.getClass());
    }

    private static void finish(Object argument, MemorySegment copy) {
        if (copy == null) return;
        if (argument instanceof NativeOut out) copyOut(copy, out.array());
        copy.fill((byte) 0);
    }

    private static void copyOut(MemorySegment copy, Object array) {
        if (array instanceof byte[] bytes) MemorySegment.copy(copy, JAVA_BYTE, 0, bytes, 0, bytes.length);
        if (array instanceof int[] ints) MemorySegment.copy(copy, JAVA_INT, 0, ints, 0, ints.length);
        if (array instanceof long[] longs) MemorySegment.copy(copy, JAVA_LONG, 0, longs, 0, longs.length);
    }

    private Object unmarshal(Object value) throws Throwable {
        return switch (result) {
            case BUFFER -> take((MemorySegment) value);
            case ADDRESS -> ((MemorySegment) value).address();
            case TEXT -> text((MemorySegment) value);
            default -> value;
        };
    }

    private static String text(MemorySegment value) {
        return value.reinterpret(Long.MAX_VALUE).getString(0, StandardCharsets.UTF_8);
    }

    private static byte[] take(MemorySegment value) throws Throwable {
        MemorySegment data = value.get(ADDRESS, 0);
        long length = value.get(JAVA_LONG, ADDRESS.byteSize());
        MemorySegment error = value.get(ADDRESS, BUFFER.byteSize());
        boolean empty = data.address() == 0 || length == 0;
        if (empty && error.address() != 0) {
            String message = text(error);
            FREE_TEXT.invokeExact(error);
            throw LastFailure.withMessage(message);
        }
        try {
            return empty ? new byte[0] : data.reinterpret(length).toArray(JAVA_BYTE);
        } finally {
            FREE_BUFFER.invokeExact(value.asSlice(0, BUFFER));
        }
    }
}

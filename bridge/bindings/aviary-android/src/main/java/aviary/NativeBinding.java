package aviary;

import java.nio.charset.StandardCharsets;

/** Binds the engine's functions through JNI. */
final class NativeBinding implements NativeCall {
    static {
        System.loadLibrary("aviary_jni");
    }

    private final int function;
    private final NativeType result;

    private NativeBinding(int function, NativeType result) {
        this.function = function;
        this.result = result;
    }

    static NativeCall bind(String name, NativeType result, NativeType... parameters) {
        int function = NativeMethods.find(name);
        if (function < 0 || NativeMethods.parameters(function) != parameters.length)
            throw new IllegalStateException("symbol not found: " + name);
        return new NativeBinding(function, result);
    }

    @Override public Object call(Object[] arguments) throws Throwable {
        long[] words = new long[arguments.length];
        Object[] arrays = new Object[arguments.length];
        for (int i = 0; i < arguments.length; i++) {
            Object value = arguments[i] instanceof NativeOut out ? out.array() : arguments[i];
            int width = elementSize(value);
            if (width == 0) {
                words[i] = scalar(value);
                continue;
            }
            arrays[i] = value;
            words[i] = value == arguments[i] ? width : -width;
        }
        byte[][] answer = result == NativeType.BUFFER || result == NativeType.TEXT ? new byte[2][] : null;
        long word = NativeMethods.call(function, words, arrays, answer);
        return unmarshal(word, answer);
    }

    private static int elementSize(Object value) {
        if (value instanceof byte[]) return Byte.BYTES;
        if (value instanceof short[]) return Short.BYTES;
        if (value instanceof int[]) return Integer.BYTES;
        return value instanceof long[] ? Long.BYTES : 0;
    }

    private static long scalar(Object value) {
        if (value == null) return 0;
        if (value instanceof Number number) return number.longValue();
        if (value instanceof Callback callback) return NativeMethods.callback(callback.ordinal());
        throw new IllegalArgumentException("not a native value: " + value.getClass());
    }

    private Object unmarshal(long word, byte[][] answer) throws Throwable {
        switch (result) {
            case BYTE: return (byte) word;
            case SHORT: return (short) word;
            case INT: return (int) word;
            case LONG:
            case ADDRESS: return word;
            case VOID: return null;
            default: break;
        }
        if (answer[1] != null) throw LastFailure.withMessage(new String(answer[1], StandardCharsets.UTF_8));
        return result == NativeType.TEXT ? new String(answer[0], StandardCharsets.UTF_8) : answer[0];
    }
}

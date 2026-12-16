package aviary;

import java.nio.charset.StandardCharsets;
import java.util.Arrays;

/**
 * One function of the engine, called with Java values. A string is passed as
 * UTF-8 and the copy wiped, because it may be a passphrase. A
 * {@link NativeHandle} cannot be closed while a call uses it.
 */
final class NativeFunction {
    private final NativeCall target;

    NativeFunction(String name, NativeType result, NativeType... parameters) {
        target = NativeBinding.bind(name, result, parameters);
    }

    Object invoke(Object... arguments) throws Throwable {
        Object[] values = new Object[arguments.length];
        int ready = 0;
        try {
            for (; ready < values.length; ready++) values[ready] = resolve(arguments[ready]);
            return target.call(values);
        } finally {
            for (int i = 0; i < ready; i++) release(arguments[i], values[i]);
        }
    }

    private static Object resolve(Object argument) {
        if (argument instanceof NativeHandle handle) return handle.acquire();
        if (!(argument instanceof String text)) return argument;
        byte[] utf8 = text.getBytes(StandardCharsets.UTF_8);
        byte[] terminated = Arrays.copyOf(utf8, utf8.length + 1);
        Arrays.fill(utf8, (byte) 0);
        return terminated;
    }

    private static void release(Object argument, Object value) {
        if (argument instanceof NativeHandle handle) handle.release();
        if (argument instanceof String) Arrays.fill((byte[]) value, (byte) 0);
    }
}

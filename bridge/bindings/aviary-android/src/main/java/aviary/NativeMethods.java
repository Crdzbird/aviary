package aviary;

/** The methods libaviary_jni.so implements. It registers them when it loads. */
final class NativeMethods {
    private NativeMethods() {}

    /** The index of an engine function, or -1. */
    static native int find(String name);

    /** How many parameters the function takes. */
    static native int parameters(int function);

    /**
     * Calls a function. An array argument is in {@code arrays} and its word is the
     * size of one element, negative when the engine fills the array. Bytes and text
     * come back in {@code answer[0]}, the message of a failure in {@code answer[1]}.
     */
    static native long call(int function, long[] words, Object[] arrays, byte[][] answer);

    /** The C function that forwards to {@link Callbacks}. */
    static native long callback(int kind);
}

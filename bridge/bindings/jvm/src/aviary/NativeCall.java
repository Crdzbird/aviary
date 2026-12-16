package aviary;

/**
 * One function of the engine as a platform binds it. Arguments are boxed
 * numbers, arrays, {@link NativeOut}, {@link Callback} or null; a pointer is a
 * Long. Arrays are copied for the call and the copies wiped, because they may
 * hold keys.
 */
interface NativeCall {
    Object call(Object[] arguments) throws Throwable;
}

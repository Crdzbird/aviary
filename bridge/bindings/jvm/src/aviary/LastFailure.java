package aviary;

/**
 * Why the engine call just made on this thread failed. The engine keeps it per
 * thread until the next call that can fail, and releasing an object leaves it.
 */
final class LastFailure {
    private static final NativeFunction STATUS = new NativeFunction("aviary_last_status", NativeType.INT);
    private static final NativeFunction REASON = new NativeFunction("aviary_last_error", NativeType.TEXT);

    private LastFailure() {}

    /** The failure of a call that answers with a null handle or a status. */
    static AviaryException of(String what) throws Throwable {
        int status = (int) STATUS.invoke();
        String reason = (String) REASON.invoke();
        return new AviaryException(status, reason.isEmpty() ? what + " failed" : what + ": " + reason);
    }

    /** The failure of a call that returned its own message. */
    static AviaryException withMessage(String message) throws Throwable {
        return new AviaryException((int) STATUS.invoke(), message);
    }
}

package aviary;

/** A failure the engine reported, with its kind and its reason. */
public final class AviaryException extends RuntimeException {
    /** The kinds of failure, in the order of the engine's status codes after success. */
    public enum Status { FAILED, GENESIS_SEALED, BAD_INPUT, NOT_FOUND, NO_MEMORY }

    private static final long serialVersionUID = 1;
    private static final Status[] KINDS = Status.values();

    private final Status status;

    AviaryException(int code, String message) {
        super(message);
        status = code >= 1 && code <= KINDS.length ? KINDS[code - 1] : Status.FAILED;
    }

    public Status status() { return status; }
}

package aviary;

/**
 * The C types of the engine's functions. ADDRESS is any pointer, TEXT a string
 * the engine owns, and BUFFER an AviaryBufferResult, which a call returns as
 * its bytes or throws as the engine's message.
 */
enum NativeType { VOID, BYTE, SHORT, INT, LONG, ADDRESS, TEXT, BUFFER }

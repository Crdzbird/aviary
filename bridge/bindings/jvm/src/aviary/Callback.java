package aviary;

/** The C function types the engine calls back, each served by {@link Callbacks}. */
enum Callback { EVENT, FINALIZED, TRANSACTIONS, JUSTIFY, VERIFY, PROPOSER }

package aviary;

import java.util.Arrays;

/** Checks that a failure carries its kind and the engine's reason. */
final class FailureChecks {
    private FailureChecks() {}

    static void run(Aviary aviary) {
        byte[] garbage = {1, 2, 3};
        expect(AviaryException.Status.BAD_INPUT, "node restore: ", () -> aviary.restoreNode(garbage));
        expect(AviaryException.Status.BAD_INPUT, "keystore load: ", () -> aviary.loadKeyStore(garbage));
        try (Aviary.Node node = aviary.createNode(7)) {
            for (int i = 1; i <= 5; i++) node.produceBlock(i);
            expect(AviaryException.Status.GENESIS_SEALED, "sealed", () -> node.credit(new byte[32], 1));
            expect(AviaryException.Status.NOT_FOUND, "no block at height", () -> node.blockAt(9));
            if (node.prune(4) != 3) throw new IllegalStateException("three blocks below height 4");
            expect(AviaryException.Status.NOT_FOUND, "no block at height", () -> node.blockAt(3));
            if (node.prune(100) != 1) throw new IllegalStateException("the newest block must stay");
            byte[] snapshot = node.snapshot();
            expect(AviaryException.Status.FAILED, "pruned", () -> aviary.restoreNode(snapshot, true));
            try (Aviary.Node back = aviary.restoreNode(snapshot)) {
                if (back.height() != 5 || !Arrays.equals(back.stateRoot(), node.stateRoot()))
                    throw new IllegalStateException("a pruned node must still restore");
            }
        }
        System.out.println("failure reasons: OK");
    }

    private static void expect(AviaryException.Status status, String reason, Runnable call) {
        try {
            call.run();
        } catch (AviaryException e) {
            if (e.status() == status && e.getMessage().contains(reason)) return;
            throw new IllegalStateException("another failure than " + status + ": " + e.status(), e);
        }
        throw new IllegalStateException("must fail with " + status);
    }
}

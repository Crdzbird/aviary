package aviary;

import java.io.File;
import java.util.Scanner;

/** Closing, callbacks that throw, and memory across many calls. */
final class LifecycleChecks {
    private LifecycleChecks() {}

    static void run(Aviary bc) throws Exception {
        closing(bc);
        throwingCallback(bc);
        boundedMemory(bc);
        System.out.println("lifecycle OK (closed once, refused after close, callbacks contained, memory bounded)");
    }

    private static void closing(Aviary bc) {
        Aviary.Node node = bc.createNode(7);
        node.setEventHook(json -> {});
        node.close();
        node.close();
        Aviary.KeyStore store = bc.createKeyStore("passphrase");
        store.close();
        store.close();
        refused(node::height);
        refused(() -> store.reveal(new byte[32]));
    }

    private static void throwingCallback(Aviary bc) throws Exception {
        Thread.UncaughtExceptionHandler before = Thread.currentThread().getUncaughtExceptionHandler();
        var seen = new java.util.ArrayList<Throwable>();
        Thread.currentThread().setUncaughtExceptionHandler((thread, error) -> seen.add(error));
        try (Aviary.Node node = bc.createNode(8)) {
            node.credit(node.newAccount().address(), 1);
            node.setEventHook(json -> { throw new IllegalStateException("from the hook"); });
            if (node.produceBlock(1) != 1) throw new IllegalStateException("a throwing hook must not stop the block");
        } finally {
            Thread.currentThread().setUncaughtExceptionHandler(before);
        }
        if (seen.isEmpty()) throw new IllegalStateException("the hook's exception was lost");
    }

    private static void boundedMemory(Aviary bc) throws Exception {
        byte[] message = new byte[1 << 20];
        long before = residentKilobytes();
        for (int i = 0; i < 2000; i++) bc.hash(message);
        long grown = residentKilobytes() - before;
        if (grown > 1 << 20) throw new IllegalStateException("2000 calls kept " + grown + " KiB");
    }

    private static long residentKilobytes() throws Exception {
        if (System.getProperty("os.name").startsWith("Windows")) return 0;
        if (new File("/proc/self/status").exists()) return residentFromProc();
        Process ps = new ProcessBuilder("ps", "-o", "rss=", "-p", Long.toString(ProcessHandle.current().pid())).start();
        return Long.parseLong(new String(ps.getInputStream().readAllBytes()).trim());
    }

    private static long residentFromProc() throws Exception {
        try (Scanner status = new Scanner(new File("/proc/self/status"), "UTF-8")) {
            while (status.hasNextLine()) {
                String line = status.nextLine();
                if (line.startsWith("VmRSS:")) return Long.parseLong(line.replaceAll("[^0-9]", ""));
            }
        }
        return 0;
    }

    private static void refused(Runnable call) {
        try { call.run(); } catch (RuntimeException e) { return; }
        throw new IllegalStateException("a closed object must refuse calls");
    }
}

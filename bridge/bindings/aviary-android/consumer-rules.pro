# libaviary_jni.so finds these two classes and their members by name.
-keep class aviary.NativeMethods { native <methods>; }
-keep class aviary.Callbacks {
    static void event(long, byte[]);
    static void finalized(long, long, byte[]);
    static byte[] transactions(long, long, long);
    static byte[] justify(long, byte[]);
    static boolean verify(long, byte[], byte[]);
    static int proposer(long, long, int);
}

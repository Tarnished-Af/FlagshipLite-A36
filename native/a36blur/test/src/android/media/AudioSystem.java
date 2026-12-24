package android.media;

public class AudioSystem {
    public static native int setParameters(String keyValuePairs);
    /** What reached the audio server, and what it answers next. */
    public static native String last();
    public static native void answer(int status);

    static void check(String send, String arrives, int result) {
        answer(result == 100 ? -32 : result == 0 ? 0 : -22);
        int got = setParameters(send);
        if (got != result || !java.util.Objects.equals(last(), arrives)) throw new AssertionError(send + ": " + got + ", " + last());
    }
    public static void test() {
        check("volume=5", "volume=5", 0);
        check("g_interpreter_mode=2", "volume=5", 0);
        check("g_interpreter_mode=1", "volume=5", 0);
        check("g_interpreter_mode=0", "g_interpreter_mode=0", 0);
        check("g_interpreter=2;x=\u00fc", "g_interpreter=2;x=\u00fc", 1);
        check(null, "", 100);
        System.out.println("audio ok");
    }
}

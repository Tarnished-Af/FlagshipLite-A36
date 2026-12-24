package android.media;

public class AudioSystem {
    public static native int setParameters(String keyValuePairs);
    public static native int setPhoneState(int state, int uid);
    public static native int lastState();
    public static native void screening(int on);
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
        answer(0);
        for (int on = 0; on < 2; on++) {
            screening(on);
            for (int state = 0; state < 7; state++)
                if (setPhoneState(state, 1000) != 0 || lastState() != (on == 1 && state == 4 ? 2 : state)) throw new AssertionError("phone state " + state);
        }
        answer(-32);
        if (setPhoneState(2, 1000) != 100) throw new AssertionError("audio server died");
        answer(-22);
        if (setPhoneState(2, 1000) != 1) throw new AssertionError("phone state failed");
        System.out.println("audio ok");
    }
}

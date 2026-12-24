package android.media;

public class AudioSystem {
    public static native int setParameters(String keyValuePairs);
    public static native int setPhoneState(int state, int uid);
    public static native int lastState();
    public static native int muteMicrophone(boolean on);
    public static native boolean isMicrophoneMuted();
    public static native int realMute();
    static native void expectMute(int on, int answer);

    /** What the apps and what the audio server see: mode, microphone. */
    static void sees(int mode, boolean app, boolean real, String when) {
        if (lastState() != mode || isMicrophoneMuted() != app || (realMute() != 0) != real)
            throw new AssertionError(when + ": " + lastState() + " " + isMicrophoneMuted() + " " + realMute());
    }
    static void screeningCall() {
        answer(0);
        setPhoneState(0, 1000);
        muteMicrophone(false);
        screening(1);
        expectMute(1, 0);
        setPhoneState(1, 1000);
        sees(1, false, false, "ringing");
        setPhoneState(4, 1000);
        sees(2, false, true, "screening");
        muteMicrophone(false);
        sees(2, false, true, "One UI cannot open the microphone meanwhile");
        setPhoneState(4, 1000);
        sees(2, false, true, "screening twice");
        expectMute(0, 0);
        setPhoneState(2, 1000);
        sees(2, false, false, "answered");
        muteMicrophone(true);
        sees(2, true, true, "muted in a normal call");
        setPhoneState(0, 1000);
        sees(0, true, true, "still muted");
        setPhoneState(4, 1000);
        setPhoneState(0, 1000);
        sees(0, true, true, "muted before, muted after");
        muteMicrophone(false);
        setPhoneState(4, 1000);
        muteMicrophone(true);
        sees(2, true, true, "muted while screening");
        setPhoneState(2, 1000);
        sees(2, true, true, "and still after it");
        muteMicrophone(false);
        setPhoneState(0, 1000);
        expectMute(0, -1);
        setPhoneState(4, 1000);
        sees(4, false, false, "without a mute the call is not connected");
        expectMute(0, 0);
        setPhoneState(0, 1000);
        /* A Wi-Fi call, with the numbers the phone sent. */
        setParameters("g_call_state=1048608");
        setPhoneState(1, 1000);
        sees(1, false, false, "Wi-Fi call rings");
        setPhoneState(4, 1000);
        sees(3, false, true, "screening a Wi-Fi call");
        if (!last().equals("audioParam;l_screen_call=on")) throw new AssertionError(last());
        setPhoneState(3, 1000);
        sees(3, false, false, "Wi-Fi call answered");
        if (!last().equals("audioParam;l_screen_call=off")) throw new AssertionError(last());
        setParameters("g_call_state=16777232");
        setPhoneState(0, 1000);
        if (!last().equals("g_call_state=16777232")) throw new AssertionError("only once: " + last());
        setParameters("g_call_state=514");
        setPhoneState(4, 1000);
        sees(2, false, true, "screening a mobile call after it");
        if (!last().equals("g_call_state=514")) throw new AssertionError("only for Wi-Fi: " + last());
        setPhoneState(0, 1000);
        screening(2);
        setPhoneState(4, 1000);
        sees(2, false, false, "open microphone for tests");
        setPhoneState(0, 1000);
        screening(0);
        System.out.println("screening ok, audio follows");
    }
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
        if (setPhoneState(4, 1000) != 0 || lastState() != 2) throw new AssertionError("screening is not on by default");
        setPhoneState(0, 1000);
        for (int on = 0; on < 2; on++) {
            screening(on);
            for (int state = 0; state < 7; state++)
                if (setPhoneState(state, 1000) != 0 || lastState() != (on == 1 && state == 4 ? 2 : state)) throw new AssertionError("phone state " + state);
        }
        answer(-32);
        if (setPhoneState(2, 1000) != 100) throw new AssertionError("audio server died");
        answer(-22);
        if (setPhoneState(2, 1000) != 1) throw new AssertionError("phone state failed");
        screeningCall();
        System.out.println("audio ok");
    }
}

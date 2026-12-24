package android.os;

import com.samsung.android.feature.SemFloatingFeature;

public class Process {
    private static native void setArgV0Native(String name);
    /** The name that reached the system. */
    private static native String lastName();

    private static void start(String name, boolean hasVersion) {
        setArgV0Native(name);
        if (!name.equals(lastName())) throw new AssertionError(name + ": " + lastName());
        String flags = SemFloatingFeature.all();
        if (flags.contains("AI_VERSION=20263") != hasVersion || !flags.contains("SUPPORT_C2PA=TRUE")) throw new AssertionError(name + ": " + flags);
    }
    public static void test() {
        start("system_server", true);
        start("com.sec.android.mimage.photoretouching", true);
        start("com.samsung.android.visual.cloudcore:other", true);
        start("com.samsung.android.visual.cloudcore", false);
        start("com.samsung.android.visual.cloudcore", false);
        try {
            setArgV0Native(null);
            throw new AssertionError("no exception for null");
        } catch (IllegalArgumentException expected) { }
        System.out.println("process name ok");
    }
}

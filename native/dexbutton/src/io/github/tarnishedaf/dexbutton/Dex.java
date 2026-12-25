package io.github.tarnishedaf.dexbutton;

import android.content.Context;
import android.hardware.display.DisplayManager;
import android.util.Log;
import android.view.Display;
import java.io.File;
import java.io.FileWriter;
import java.io.IOException;

final class Dex {
    static final String TAG = "DexButton";

    private Dex() {}

    /** The flag has no public constant, so read it from the display's description. */
    static boolean isOn(Context context) {
        for (Display d : context.getSystemService(DisplayManager.class).getDisplays()) {
            if (d.toString().contains("FLAG_WIRELESS_DEX_DISPLAY")) return true;
        }
        return false;
    }

    /**
     * Samsung's touchpad can only be opened by the system or root. The module's
     * bin/dex-watch.sh watches this file and opens it for us.
     */
    static void ask(Context context, String request) {
        try (FileWriter out = new FileWriter(new File(context.getDataDir(), "request"))) {
            out.write(request + "\n");
        } catch (IOException e) {
            Log.w(TAG, "Could not ask the module: " + request, e);
        }
    }
}

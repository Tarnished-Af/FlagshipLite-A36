package android.view;

import android.graphics.Bitmap;

/** A live wallpaper that is dark blue on the left and red on the right. The first picture is still black. */
public class WindowManagerGlobal {
    static final int LEFT = 0x26242c, OTHER = 0x207040, RIGHT = 0x922e2b;
    static volatile int shots, left = LEFT;
    private static final WindowManagerGlobal instance = new WindowManagerGlobal();
    final java.util.ArrayList<View> mViews = new java.util.ArrayList<>();
    public static WindowManagerGlobal getInstance() { return instance; }
    public static IWindowManager getWindowManagerService() {
        return () -> {
            if (Thread.currentThread() == SurfaceControl.main) throw new IllegalStateException("the lock screen waits");
            Bitmap b = Bitmap.wallpaper(1080, 2340);
            if (shots > 0)
                for (int y = 0; y < b.height; y++)
                    for (int x = 0; x < b.width; x++) {
                        int c = x < 540 ? left : RIGHT, at = y * b.getRowBytes() + x * 4;
                        b.pixels.put(at, (byte) (c >> 16)).put(at + 1, (byte) (c >> 8)).put(at + 2, (byte) c).put(at + 3, (byte) 255);
                    }
            shots++;
            return b;
        };
    }
}

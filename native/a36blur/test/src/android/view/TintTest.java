package android.view;

import android.graphics.Rect;

/** Stand-ins for the phone's surface functions; keeps the state of every tint layer. */
class TintTest {
    static class Layer { long parent; int z; float alpha = 1, corner; float[] color; Rect crop; }
    static final java.util.Map<Long, Layer> layers = new java.util.HashMap<>();

    static class Region extends SemBlurRegionData {
        final Rect rect; final float alpha;
        Region(float alpha, int w, int h) { super(false); this.alpha = alpha; rect = new Rect(0, 0, w, h); }
        Rect getRect() { return rect; }
        float getAlpha() { return alpha; }
        SemBlurInfo.ColorCurve getColorCurve() {
            SemBlurInfo.ColorCurve c = new SemBlurInfo.ColorCurve();
            c.mMinX = 15; c.mMinY = 14; c.mMaxX = 255; c.mMaxY = 129;
            return c;
        }
    }
    static void check(boolean ok, String what) { if (!ok) throw new AssertionError(what); }
    static void draw(long window, SemBlurRegionData... r) { SurfaceControl.nativeSetBlurRegionsEx(1, window, r); }

    static void run() {
        layers.clear();
        draw(100, new Region(1, 300, 300));
        check(layers.isEmpty(), "small regions get no tint");
        draw(100, new Region(0.5f, 1080, 2340), new Region(1, 200, 200));
        check(layers.size() == 1, "one tint");
        Layer l = layers.values().iterator().next();
        check(l.parent == 100 && l.z == -1000 && l.crop.right == 1080 && l.corner == 1, "tint placement");
        check(Math.abs(l.color[0] - 71.5f / 255) < 0.001f && Math.abs(l.alpha - 0.5f * (1 - 115f / 240)) < 0.001f, "tint look");
        draw(100);
        check(l.alpha == 0, "tint hidden with the blur");
        draw(100, new Region(1, 1080, 2340));
        check(layers.size() == 1 && l.alpha > 0.5f, "tint reused");
        for (int i = 0; i < 40; i++) draw(200 + i, new Region(1, 1080, 2340));
        int kept = 0;
        for (Layer x : layers.values()) if (x.parent != 0) kept++;
        check(kept == 16, "old windows let go of their tint: " + kept);
        check(SurfaceControl.released() == layers.size() - kept, "removed tints are freed");
        draw(101, new Region(1, 1080, 2340), new Region(1, 1080, 2340), new Region(1, 1080, 2340), new Region(1, 1080, 2340));
        keypad();
        System.out.println("tint ok");
    }

    /** A PIN pad button: small, weaker blur, and a curve that lifts dark colors. */
    static class Key extends Region {
        Key(float alpha, int x) { super(alpha, 0, 0); rect.left = x; rect.right = x + 200; rect.top = 900; rect.bottom = 1100; }
        int getBlurRadius() { return 128; }
        SemBlurInfo.ColorCurve getColorCurve() {
            SemBlurInfo.ColorCurve c = new SemBlurInfo.ColorCurve();
            c.mMinX = 15; c.mMinY = 50; c.mMaxX = 230; c.mMaxY = 180;
            return c;
        }
    }
    static int visible(int z) {
        int n = 0;
        for (Layer l : layers.values()) if (l.parent == 300 && l.z == z && l.alpha > 0) n++;
        return n;
    }
    static void keypad() {
        Region background = new Region(1, 1080, 2340);
        draw(300, background);
        check(visible(-1000) == 1 && visible(1000) == 0, "background alone is tinted");
        SemBlurRegionData[] pad = new SemBlurRegionData[14];
        pad[0] = background;
        for (int i = 1; i < 14; i++) pad[i] = new Key(0.5f, 10 * i);
        draw(300, pad);
        check(visible(-1000) == 0 && visible(1000) == 13, "PIN pad: light buttons, no dark background");
        for (Layer l : layers.values())
            if (l.z == 1000) check(Math.abs(l.alpha - 0.1f) < 0.001f && l.color[0] == 1 && l.crop.top == 900, "button look");
        int made = layers.size();
        draw(300, pad);
        check(layers.size() == made, "layers reused");
        SemBlurRegionData[] many = new SemBlurRegionData[30];
        many[0] = background;
        for (int i = 1; i < 30; i++) many[i] = new Key(1, 10 * i);
        draw(300, many);
        check(visible(1000) == 16, "button limit");
        draw(300, background, new Region(1, 300, 300));
        check(visible(-1000) == 1 && visible(1000) == 0, "PIN pad closed");
        draw(300);
        check(visible(-1000) == 0 && visible(1000) == 0, "all hidden");
        draw(300, new Key(1, 0));
        check(visible(1000) == 0, "no background, no keypad");
        System.out.println("keypad ok");
    }
}

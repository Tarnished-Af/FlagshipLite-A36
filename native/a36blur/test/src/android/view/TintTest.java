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
        System.out.println("tint ok");
    }
}

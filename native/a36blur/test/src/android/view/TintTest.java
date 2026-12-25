package android.view;

import android.graphics.Rect;
import java.util.ArrayList;
import java.util.List;

/** Checks the layers behind a window; SurfaceControl's stand-ins keep their state here. */
class TintTest {
    static class Layer { long parent; int z; float alpha = 1, corner; float[] color = {0, 0, 0}; /* solid black, as on the phone */ Rect crop; float x, y; android.hardware.HardwareBuffer buffer; }
    static final java.util.Map<Long, Layer> layers = new java.util.TreeMap<>();
    static long next = 5000;

    static class Region extends SemBlurRegionData {
        final Rect rect;
        final float alpha;
        final int radius;
        final int[] curve;
        float bgMax = -1;
        Region(int radius, float alpha, int x, int y, int w, int h, int... curve) {
            super(false);
            this.radius = radius; this.alpha = alpha; this.curve = curve;
            rect = new Rect(x, y, x + w, y + h);
        }
        int getBlurRadius() { return radius; }
        Rect getRect() { return rect; }
        float getAlpha() { return alpha; }
        SemBlurInfo.ColorCurve getColorCurve() {
            SemBlurInfo.ColorCurve c = new SemBlurInfo.ColorCurve();
            c.mMinX = curve[0]; c.mMinY = curve[1]; c.mMaxX = curve[2]; c.mMaxY = curve[3]; c.mCurveBias = curve[4];
            return c;
        }
        SemBlurInfo.BGColorAdjustment getBGColorAdjustment() {
            if (bgMax < 0) return null;
            SemBlurInfo.BGColorAdjustment b = new SemBlurInfo.BGColorAdjustment();
            b.mAmount = 0.1f; b.mMinLevel = 0.18f; b.mMaxLevel = bgMax;
            return b;
        }
    }
    /** The looks One UI asked for on the phone. */
    static Region panel(float a) { return new Region(400, a, 0, 0, 1080, 2340, 15, 14, 255, 129, 10); }
    static Region key(float a, int i) { return new Region(128, a, 60 * i, 900, 200, 200, 15, 50, 230, 180, 50); }
    static Region card(float a, int i) { return new Region(300, a, 55, 213 + 226 * i, 970, 200, 5, 22, 250, 142, -23); }

    static void check(boolean ok, String what) { if (!ok) throw new AssertionError(what); }
    static void near(float a, float b, String what) { check(Math.abs(a - b) < 0.005f, what + ": " + a + " instead of " + b); }
    static void draw(long window, SemBlurRegionData... r) {
        SurfaceControl.nativeSetBlurRegionsEx(1, window, r);
        for (Layer l : layers.values()) {
            if (l.parent != window || l.alpha == 0) continue;
            check(r.length > 0 || (l.color[0] < 0 && l.z != -1000), "nothing left on screen without blur");  // empty frames may stay
            check(l.z != -1000 || l.color[0] < 0, "the blur layer has no fill");
            check(l.color[0] < 0 || l.alpha <= 0.9f, "no layer hides the screen");
        }
    }

    static void sleep(int ms) { try { Thread.sleep(ms); } catch (InterruptedException e) { throw new AssertionError(e); } }
    static long blur(long window) {
        for (java.util.Map.Entry<Long, Layer> e : layers.entrySet())
            if (e.getValue().parent == window && e.getValue().z == -1000) return e.getKey();
        return 0;
    }
    /** Visible tints of a window, lowest first. */
    static List<Layer> tints(long window) {
        List<Layer> l = new ArrayList<>();
        for (Layer x : layers.values()) if (x.parent == window && x.z != -1000 && x.z != -1 && x.alpha > 0 && x.color[0] >= 0) l.add(x);
        l.sort((a, b) -> a.z - b.z);
        for (int i = 0; i < l.size(); i++) check(l.get(i).z > -1000 && l.get(i).z < 0, "tint between blur and window");
        return l;
    }

    static void run() {
        int before = layers.size();
        draw(90);
        check(layers.size() == before, "a window without blur gets no layers");

        draw(100, panel(0.5f));
        check(SurfaceControl.blurCount(blur(100)) == 1 && SurfaceControl.blurCount(100) == 0, "blur is behind the window");
        Layer l = tints(100).get(0);
        near(l.color[0], 0.28f, "panel gray"); near(l.alpha, 0.26f, "panel alpha");
        check(l.crop.right == 1080 && l.color[0] == l.color[2], "panel tint covers it");
        draw(100);
        check(tints(100).isEmpty() && SurfaceControl.blurCount(blur(100)) == 0, "all hidden with the blur");

        SemBlurRegionData[] pad = new SemBlurRegionData[14];
        pad[0] = panel(1);
        for (int i = 1; i < 14; i++) pad[i] = key(0.5f, i);
        draw(300, pad);
        for (Layer k : tints(300)) check(k.color[0] == 1 && k.color[2] == 1, "white buttons until there is a picture");
        for (int i = 0; i < 100 && WindowManagerGlobal.shots < 2; i++) sleep(50);
        sleep(1600);
        int shots = WindowManagerGlobal.shots;
        sleep(1100);
        check(shots == WindowManagerGlobal.shots && shots < 9, "no more pictures without a clock");
        draw(300, pad);
        check(tints(300).size() == 13, "PIN pad: 13 buttons, background without tint");
        for (Layer k : tints(300)) { near(k.alpha, 0.12f, "button alpha"); check(k.crop.top == 900, "button place"); }
        check(SurfaceControl.lastRadius(blur(300)) == 400, "buttons blurred like the background");

        Layer left = tints(300).get(0), right = tints(300).get(12);
        check(left.color[2] == 1 && left.color[0] > 0.9f, "button over dark blue"); check(right.color[0] == 1 && right.color[1] < 0.5f, "button over red");
        check(android.graphics.Bitmap.open == 0, "pictures are given back");

        int made = layers.size();
        draw(300, panel(1), card(1, 0), card(1, 1));
        check(tints(300).size() == 3 && layers.size() == made, "layers reused by other content");
        Layer c = tints(300).get(2);
        near(c.color[0], 0, "card gray"); near(1 - c.alpha, 1 - 0.6f * (1 - 0.476f), "white becomes this on a card");
        check(c.crop.top == 439 && c.crop.bottom == 639 && SurfaceControl.lastRadius(blur(300)) == 300, "card look");
        near(c.corner, 1357, "one radius per corner");

        Region shade = new Region(250, 1, 0, 0, 1080, 2340, 0, 0, 255, 255, 0);
        shade.bgMax = 0.75f;
        draw(300, shade, card(1, 0));
        near(tints(300).get(0).alpha, 0.25f, "shade alpha"); near(tints(300).get(0).color[0], 0, "shade gray");
        check(tints(300).size() == 2, "shade and card");

        Region edit = new Region(90, 1, 130, 315, 820, 1587, 5, 20, 250, 185, -8);
        draw(300, edit);
        near(tints(300).get(0).alpha, 0.6f * (1 - 165f / 245), "home edit card alpha");
        check(tints(300).get(0).color[0] < 0.15f, "home edit card is not foggy");

        stack();
        /* The app drawer without Good Lock asks for more than everything. */
        draw(300, new Region(250, 3, 0, 0, 1080, 2340, 15, 34, 255, 175, 10));
        near(tints(300).get(0).alpha, 0.4125f, "app drawer tint lets the blur through");

        SemBlurRegionData[] many = new SemBlurRegionData[60];
        for (int i = 0; i < 60; i++) many[i] = card(1, i);
        draw(300, many);
        check(tints(300).size() == 32 && SurfaceControl.blurCount(blur(300)) == 60, "tint limit");
        draw(300, key(1, 0));
        check(tints(300).size() == 1 && tints(300).get(0).color[0] < 1, "a button alone is no PIN pad");

        SurfaceControl.behind(0);
        draw(300, panel(1), card(1, 0));
        check(tints(300).isEmpty() && layers.get(blur(300)).alpha == 0, "switched off: layers hidden");
        check(SurfaceControl.blurCount(300) == 2 && SurfaceControl.blurCount(blur(300)) == 0, "switched off: blur on the window");
        SurfaceControl.behind(1);
        draw(300, panel(1), card(1, 0));
        check(tints(300).size() == 2 && SurfaceControl.blurCount(300) == 0 && SurfaceControl.blurCount(blur(300)) == 2, "switched on again");

        for (int i = 0; i < 40; i++) draw(2000 + i, panel(1), card(1, 0));
        int kept = 0;
        for (Layer x : layers.values()) if (x.parent != 0) kept++;
        check(kept == 16 * 3, "old windows let go of their layers: " + kept);
        check(SurfaceControl.released() == layers.size() - kept, "removed layers are freed");
        System.out.println("tint ok");
    }

    /** The tint inside a layer that shows only a part of it. */
    static Layer[] cut(long window) {
        for (java.util.Map.Entry<Long, Layer> e : layers.entrySet())
            if (e.getValue().parent == window && e.getValue().z != -1000 && e.getValue().color[0] < 0)
                for (Layer l : layers.values()) if (l.parent == e.getKey() && l.alpha > 0) return new Layer[] {e.getValue(), l};
        return null;
    }

    /** Stacked notifications, with the places measured on a screenshot. */
    static void stack() {
        Region front = new Region(300, 1, 37, 338, 1006, 203, 5, 22, 250, 142, -23), behind = new Region(300, 0.5f, 77, 352, 926, 203, 5, 22, 250, 142, -23);
        for (int order = 0; order < 2; order++) {
            draw(300, order == 0 ? behind : front, order == 0 ? front : behind);
            check(tints(300).size() == 1 && tints(300).get(0).crop.top == 338, "the front card has its tint");
            Layer[] c = cut(300);
            check(c != null && c[0].z < -1 && c[0].crop.top == 541 && c[0].crop.bottom == 555 && c[0].crop.left == 77, "the one behind shows only below it");
            check(c[1].crop.top == 352 && c[1].crop.bottom == 555 && c[1].corner == 1357, "and keeps its corners");
            near(c[1].alpha, 0.5f * 0.3143f, "and its strength");
        }
        draw(300, front, new Region(300, 1, 200, 400, 300, 80, 5, 22, 250, 142, -23));
        check(tints(300).size() == 2 && cut(300) == null, "a button on a card keeps its tint, and nothing is left of the stack");
        draw(300, new Region(300, 0.5f, 77, 345, 926, 190, 5, 22, 250, 142, -23), front);
        check(tints(300).size() == 1 && cut(300) == null, "a card fully behind another one is not seen");
        draw(300, card(1, 0), card(1, 1));
        check(tints(300).size() == 2 && cut(300) == null, "cards below each other are whole");
        draw(300, behind, front);
        check(cut(300) != null, "a stack again");
        draw(300);
        check(tints(300).isEmpty() && cut(300) == null, "all of it goes with the blur");
    }

    /** In the launcher, which has strengths of its own. */
    static void runOnHome() {
        draw(100, new Region(250, 3, 0, 0, 1080, 2340, 15, 34, 255, 175, 10));
        near(tints(100).get(0).alpha, 0.55f * 0.4125f, "app drawer tint");
        check(SurfaceControl.lastRadius(blur(100)) == 62, "app drawer blur");
        draw(100, new Region(44, 1, 130, 315, 820, 1587, 5, 20, 250, 185, -8));
        check(tints(100).isEmpty() && SurfaceControl.lastRadius(blur(100)) == 11, "home edit has a light blur and no tint");
        System.out.println("home ok");
    }

    /** With debug.a36blur.behind 0. */
    static void runOnWindow() {
        draw(100, panel(1), card(1, 0));
        check(layers.isEmpty() && SurfaceControl.blurCount(100) == 2, "blur on the window, no layers");
        System.out.println("window ok");
    }
}

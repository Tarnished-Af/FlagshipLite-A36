package android.view;

import android.graphics.Path;
import android.graphics.Rect;
import java.awt.Font;
import java.awt.Shape;
import java.awt.font.FontRenderContext;
import java.awt.geom.AffineTransform;

/** Cuts clock digits into boxes and compares the boxes with the digits. */
class ShapeTest {
    static Shape clock(String text, String font, int size, int x, int y) {
        Shape s = new Font(font, Font.BOLD, size).createGlyphVector(new FontRenderContext(null, true, true), text).getOutline();
        java.awt.geom.Rectangle2D b = s.getBounds2D();
        return AffineTransform.getTranslateInstance(x - b.getX(), y - b.getY()).createTransformedShape(s);
    }
    static SemBlurRegionData region(Shape s, int x, int y, int w, int h) {
        TintTest.Region r = new TintTest.Region(120, 1, x, y, w, h, 0, 0, 255, 255, 0);
        r.p = new Path(s);
        return r;
    }
    /** Share of the pixels that differ from the shape. */
    static double error(Shape s, int first, int count, int dx, int dy) {
        boolean[][] on = new boolean[1400][1200];
        for (int i = first; i < first + count; i++) {
            Rect r = new Rect(SurfaceControl.lastRect(i, 0) - dx, SurfaceControl.lastRect(i, 1) - dy, SurfaceControl.lastRect(i, 2) - dx, SurfaceControl.lastRect(i, 3) - dy);
            for (int x = r.left; x < r.right; x++)
                for (int y = r.top; y < r.bottom; y++) {
                    TintTest.check(!on[x][y], "boxes do not overlap");
                    on[x][y] = true;
                }
        }
        int wrong = 0, area = 0;
        for (int x = 0; x < 1400; x++)
            for (int y = 0; y < 1200; y++) {
                boolean in = s.contains(x + 0.5, y + 0.5);
                if (in) area++;
                if (in != on[x][y]) wrong++;
            }
        return (double) wrong / area;
    }
    static void run() {
        for (String font : new String[] {"Inter", "DejaVu Sans", "FreeSans"})
            for (int size : new int[] {200, 280, 340}) {
                Shape s = clock("04:38", font, size, 60, 300);
                java.awt.Rectangle b = s.getBounds();
                TintTest.draw(400, region(s, b.x, b.y, b.width, b.height));
                int n = SurfaceControl.blurCount(TintTest.blur(400));
                double e = error(s, 0, n, 0, 0);
                System.out.printf("%s %d: %d boxes, %.2f%% wrong%n", font, size, n, e * 100);
                TintTest.check(n > 0 && n <= 500 && e < 0.03, "boxes match the digits");
                TintTest.check(TintTest.tints(400).isEmpty(), "no tint on boxes");
            }

        Shape s = clock("12", "Inter", 300, 10, 10);
        TintTest.draw(400, TintTest.panel(1), region(s, 200, 500, 700, 400), TintTest.card(1, 0));
        int n = SurfaceControl.blurCount(TintTest.blur(400));
        TintTest.check(n > 2 && TintTest.tints(400).size() == 2, "shape beside ordinary regions");
        TintTest.check(SurfaceControl.lastRect(1, 0) == 55, "ordinary regions come first");
        TintTest.check(error(s, 2, n - 2, 200, 500) < 0.03, "path relative to its rectangle");

        TintTest.draw(400, region(null, 0, 0, 100, 100));
        TintTest.check(SurfaceControl.blurCount(TintTest.blur(400)) == 0, "empty path gives no blur");
        Shape bad = new java.awt.Polygon() { public java.awt.Rectangle getBounds() { return new java.awt.Rectangle(0, 0, -1, 0); } };
        TintTest.draw(400, TintTest.panel(1), region(bad, 0, 0, 100, 100));
        TintTest.check(SurfaceControl.blurCount(TintTest.blur(400)) == 1, "a failing path does not stop the rest");
        java.awt.geom.Path2D noise = new java.awt.geom.Path2D.Float();
        for (int x = 0; x < 60; x++) for (int y = 0; y < 60; y++) noise.append(new Rect2(x * 8, y * 8), false);
        TintTest.draw(400, region(noise, 0, 0, 500, 500));
        TintTest.check(SurfaceControl.blurCount(TintTest.blur(400)) == 0, "too many boxes gives no blur");
        glow();
        System.out.println("shape ok");
    }
    static SemBlurRegionData lifted(Shape s, float alpha) {
        TintTest.Region r = new TintTest.Region(200, alpha, 0, 0, 1080, 2340, 15, 76, 250, 255, 75);
        r.p = new Path(s);
        return r;
    }
    static TintTest.Layer glowLayer(long window) {
        for (TintTest.Layer l : TintTest.layers.values()) if (l.parent == window && l.z == -1) return l;
        return null;
    }
    /** Brighter and richer, with the same hue; the numbers are the ones measured on the phone. */
    static boolean like(int pixel, int wall) {
        float[] v = {wall >> 16 & 255, wall >> 8 & 255, wall & 255};
        double most = Math.max(v[0], Math.max(v[1], v[2])), least = Math.min(v[0], Math.min(v[1], v[2]));
        double light = 0.487 * 255 + 1.445 * most, rich = 0.93 * Math.pow(1 - least / most, 0.625);
        for (int c = 0; c < 3; c++) {
            double want = Math.min(255, light * (1 - (most - v[c]) / (most - least) * rich));
            if (Math.abs((pixel >> 8 * c & 255) - want) > 3) return false;
        }
        return true;
    }
    /** The picture that brightens the digits. */
    static void glow() {
        TintTest.draw(401, region(clock("12", "Inter", 300, 10, 10), 200, 500, 700, 400));
        TintTest.check(glowLayer(401) == null, "no glow unless One UI asks for it");

        Shape s = clock("05:17", "Inter", 300, 150, 450);
        TintTest.draw(401, lifted(s, 0.5f), TintTest.card(1, 0));
        TintTest.Layer l = glowLayer(401);
        TintTest.check(l != null && l.alpha == 0.5f, "glow follows the clock's alpha");
        java.awt.geom.Rectangle2D b = s.getBounds2D();
        int wrong = 0, full = 0, soft = 0;
        for (int y = 0; y < l.buffer.height; y++)
            for (int x = 0; x < l.buffer.width; x++) {
                int p = l.buffer.pixel(x, y), light = p & 255, green = p >> 8 & 255, blue = p >> 16 & 255, a = p >>> 24;
                TintTest.check(light <= a && green <= a && blue <= a, "the picture is not brighter than its transparency allows");
                if (a == 255 && x + l.x < 350) TintTest.check(like(p, WindowManagerGlobal.LEFT), "digits over dark blue");
                if (a == 255 && x + l.x > 730) TintTest.check(like(p, WindowManagerGlobal.RIGHT), "digits over red");
                boolean in = s.contains(x + l.x + 0.5, y + l.y + 0.5);
                if (a == 255) full++;
                else if (a > 0) soft++;
                if (in != a > 127) wrong++;
            }
        System.out.printf("glow %dx%d at %.0f,%.0f: %d full, %d soft, %d wrong pixels%n", l.buffer.width, l.buffer.height, l.x, l.y, full, soft, wrong);
        TintTest.check(full > 20000 && soft > 500 && wrong < full / 50, "glow has the shape of the digits, with soft edges");

        TintTest.sleep(500);
        int digit = 0;
        while (l.buffer.pixel(digit, 100) >>> 24 != 255) digit++;
        TintTest.check(digit + l.x < 350 && like(l.buffer.pixel(digit, 100), WindowManagerGlobal.LEFT), "a still wallpaper keeps its colors");
        int applied = SurfaceControl.applied;
        WindowManagerGlobal.left = WindowManagerGlobal.OTHER;
        TintTest.Layer old = l;
        java.util.TreeSet<Float> steps = new java.util.TreeSet<>();
        for (int i = 0; i < 750; i++) {
            TintTest.sleep(2);
            l = glowLayer(401);
            if (l == null || l == old) continue;
            float a = l.alpha;
            TintTest.check(steps.isEmpty() || a >= steps.last(), "new colors only fade in");
            steps.add(a);
        }
        System.out.printf("glow: %d steps from %.2f to %.2f%n", steps.size(), steps.first(), steps.last());
        TintTest.check(steps.size() > 8 && steps.first() < 0.15f && steps.last() == 0.5f, "new colors fade in smoothly");
        TintTest.check(old.z == -2 && old.alpha == 0 && old.x == l.x && old.y == l.y, "the old colors go away after that");
        TintTest.check(SurfaceControl.applied > applied && like(l.buffer.pixel(digit, 100), WindowManagerGlobal.OTHER), "the clock follows a live wallpaper by itself");
        applied = SurfaceControl.applied;
        TintTest.sleep(1200);
        TintTest.check(SurfaceControl.applied == applied, "nothing is painted while the wallpaper is still");

        Object before = l.buffer;
        int made = android.graphics.Bitmap.made;
        for (int i = 0; i < 5; i++) TintTest.draw(401, lifted(s, 1));
        TintTest.check(l.buffer == before && android.graphics.Bitmap.made == made && l.alpha == 1, "same clock is not drawn again");
        TintTest.draw(401, lifted(clock("05:18", "Inter", 300, 150, 450), 1));
        TintTest.check(l.buffer != before, "next minute is drawn");
        TintTest.draw(401, TintTest.panel(1));
        TintTest.check(l.alpha == 0 && old.alpha == 0, "glow goes away with the clock");

        /* The clock goes away in the middle of a fade. */
        TintTest.draw(401, lifted(s, 1));
        TintTest.sleep(700);
        WindowManagerGlobal.left = WindowManagerGlobal.LEFT;
        l = glowLayer(401);
        for (int i = 0; i < 2000 && glowLayer(401) == l; i++) TintTest.sleep(1);
        TintTest.sleep(50);
        old = l;
        l = glowLayer(401);
        TintTest.check(l != old && old.alpha == 1 && l.alpha > 0 && l.alpha < 1, "old colors stay under the new ones");
        TintTest.draw(401, TintTest.panel(1));
        TintTest.sleep(100);
        TintTest.check(l.alpha == 0 && old.alpha == 0, "a fade ends with the clock");
        TintTest.sleep(1200);
        int shots = WindowManagerGlobal.shots;
        TintTest.sleep(1200);
        TintTest.check(WindowManagerGlobal.shots == shots, "no pictures without a clock on screen");
        TintTest.check(android.hardware.HardwareBuffer.open == 0 && SurfaceControl.locks() == 0, "nothing left open");

        java.awt.geom.Path2D noise = new java.awt.geom.Path2D.Float();
        for (int x = 0; x < 60; x++) for (int y = 0; y < 60; y++) noise.append(new Rect2(200 + x * 8, 500 + y * 8), false);
        before = l.buffer;
        TintTest.draw(401, lifted(noise, 0.3f));
        TintTest.check(l.buffer != before && l.alpha == 0.3f && Math.abs(l.x - 199) < 3 && l.buffer.width < 490, "a shape that needs too many boxes is still drawn");
        TintTest.check(SurfaceControl.blurCount(TintTest.blur(401)) == 0, "and needs no blur");
        long start = System.nanoTime();
        for (int i = 0; i < 40; i++) TintTest.draw(401, lifted(clock("05:17", "Inter", 300, 150, 450 + 5 * i), 1));
        System.out.printf("moving clock: %.1f ms per frame here%n", (System.nanoTime() - start) / 40e6);

        android.hardware.HardwareBuffer.broken = true;
        TintTest.draw(401, lifted(s, 1));
        TintTest.draw(401, lifted(s, 1));
        TintTest.check(l.alpha == 0 && SurfaceControl.blurCount(TintTest.blur(401)) > 100, "without a picture the clock is still blurred");
        TintTest.draw(401);
    }
    static class Rect2 extends java.awt.geom.Rectangle2D.Float { Rect2(int x, int y) { super(x, y, 4, 4); } }
}

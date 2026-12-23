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
                TintTest.check(n > 0 && n <= 400 && e < 0.03, "boxes match the digits");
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
        System.out.println("shape ok");
    }
    static class Rect2 extends java.awt.geom.Rectangle2D.Float { Rect2(int x, int y) { super(x, y, 4, 4); } }
}

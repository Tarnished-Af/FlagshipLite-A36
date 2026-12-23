package android.graphics;

import java.awt.RenderingHints;
import java.awt.image.BufferedImage;

public class Canvas {
    private final Bitmap bitmap;
    private float x, y;
    public Canvas(Bitmap b) { bitmap = b; }
    public void translate(float dx, float dy) { x += dx; y += dy; }
    public void drawPath(Path path, Paint paint) {
        BufferedImage im = new BufferedImage(bitmap.width, bitmap.height, BufferedImage.TYPE_INT_ARGB);
        java.awt.Graphics2D g = im.createGraphics();
        if (paint.smooth) g.setRenderingHint(RenderingHints.KEY_ANTIALIASING, RenderingHints.VALUE_ANTIALIAS_ON);
        g.translate(x, y);
        g.fill(path.shape);
        for (int v = 0; v < bitmap.height; v++)
            for (int u = 0; u < bitmap.width; u++) bitmap.pixels.put(v * bitmap.getRowBytes() + u, (byte) (im.getRGB(u, v) >>> 24));
    }
}

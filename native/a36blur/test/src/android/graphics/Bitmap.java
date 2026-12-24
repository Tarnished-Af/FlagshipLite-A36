package android.graphics;

/** Rows are padded, as they may be on the phone. */
public class Bitmap {
    public static class Config { public static final Config ALPHA_8 = new Config(), ARGB_8888 = new Config(); }
    public static int made, open;
    private int size = 1;
    private boolean hardware;
    public final int width, height;
    public java.nio.ByteBuffer pixels;
    Bitmap(int w, int h) { width = w; height = h; pixels = java.nio.ByteBuffer.allocateDirect(getRowBytes() * h); }
    public static Bitmap createBitmap(int w, int h, Config c) {
        if (c != Config.ALPHA_8 || w <= 0 || h <= 0) throw new IllegalArgumentException();
        made++;
        return new Bitmap(w, h);
    }
    /** On the phone the processor cannot read this one. */
    public static Bitmap wallpaper(int w, int h) {
        Bitmap b = new Bitmap(w, h);
        b.size = 4; b.hardware = true; b.pixels = java.nio.ByteBuffer.allocateDirect(b.getRowBytes() * h);
        open++;
        return b;
    }
    public Bitmap copy(Config c, boolean mutable) {
        if (c != Config.ARGB_8888 || !hardware) throw new IllegalArgumentException();
        Bitmap b = wallpaper(width, height);
        b.pixels = pixels; b.hardware = false; pixels = null;
        return b;
    }
    public final int getWidth() { return width; }
    public final int getHeight() { return height; }
    public final int getRowBytes() { return width * size + 7; }
    public void recycle() { pixels = null; if (size == 4) open--; }
}

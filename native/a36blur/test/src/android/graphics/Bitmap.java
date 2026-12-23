package android.graphics;

/** Rows are padded, as they may be on the phone. */
public class Bitmap {
    public static class Config { public static final Config ALPHA_8 = new Config(); }
    public static int made;
    public final int width, height;
    public java.nio.ByteBuffer pixels;
    Bitmap(int w, int h) { width = w; height = h; pixels = java.nio.ByteBuffer.allocateDirect(getRowBytes() * h); }
    public static Bitmap createBitmap(int w, int h, Config c) {
        if (c != Config.ALPHA_8 || w <= 0 || h <= 0) throw new IllegalArgumentException();
        made++;
        return new Bitmap(w, h);
    }
    public final int getRowBytes() { return width + 7; }
    public void recycle() { pixels = null; }
}

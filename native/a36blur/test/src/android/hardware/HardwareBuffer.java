package android.hardware;

public class HardwareBuffer {
    public static int open;
    public static boolean broken;
    public final int width, height, stride;
    public final java.nio.ByteBuffer pixels;
    HardwareBuffer(int w, int h) {
        width = w; height = h; stride = w + 13;
        pixels = java.nio.ByteBuffer.allocateDirect(stride * h * 4).order(java.nio.ByteOrder.LITTLE_ENDIAN);
    }
    public static HardwareBuffer create(int w, int h, int format, int layers, long usage) {
        if (format != 1 || layers != 1 || usage != 0x920) throw new IllegalArgumentException();
        if (broken) throw new IllegalStateException("no memory");
        open++;
        return new HardwareBuffer(w, h);
    }
    public void close() { open--; }
    public int pixel(int x, int y) { return pixels.getInt((y * stride + x) * 4); }
}

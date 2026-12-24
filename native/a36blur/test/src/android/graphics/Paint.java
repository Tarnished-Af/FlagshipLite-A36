package android.graphics;

public class Paint {
    final boolean smooth;
    private int color;
    public volatile ColorFilter filter;
    public Paint(int flags) { smooth = flags == 1; }
    public int getColor() { return color; }
    public void setColor(int c) { color = c; }
    public ColorFilter setColorFilter(ColorFilter f) { return filter = f; }
}

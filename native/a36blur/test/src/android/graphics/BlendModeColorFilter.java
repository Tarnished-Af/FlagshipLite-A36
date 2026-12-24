package android.graphics;

public class BlendModeColorFilter extends ColorFilter {
    public final int color;
    public BlendModeColorFilter(int color, BlendMode mode) {
        if (mode != BlendMode.DST_OVER) throw new AssertionError();
        this.color = color;
    }
}

package android.graphics;

public class RegionIterator {
    private final java.util.Iterator<Rect> it;
    public RegionIterator(Region region) { it = region.rects.iterator(); }
    public final boolean next(Rect r) {
        if (!it.hasNext()) return false;
        Rect n = it.next();
        r.left = n.left; r.top = n.top; r.right = n.right; r.bottom = n.bottom;
        return true;
    }
}

package android.graphics;

import java.util.ArrayList;
import java.util.List;

/** Like Android's: turns a path into rectangles, sorted by top and left. Equal rows are joined. */
public class Region {
    final List<Rect> rects = new ArrayList<>();
    public Region() {}
    public Region(int l, int t, int r, int b) { rects.add(new Rect(l, t, r, b)); }
    public boolean setPath(Path path, Region clip) {
        rects.clear();
        if (path.shape == null) return false;
        if (path.shape.getBounds().width < 0) throw new IllegalStateException("bad path");
        java.awt.Rectangle b = path.shape.getBounds();
        List<Rect> last = new ArrayList<>();
        for (int y = b.y; y < b.y + b.height; y++) {
            List<Rect> row = new ArrayList<>();
            int start = Integer.MIN_VALUE;
            for (int x = b.x; x <= b.x + b.width; x++) {
                boolean in = path.shape.contains(x + 0.5, y + 0.5);
                if (in && start == Integer.MIN_VALUE) start = x;
                if (!in && start != Integer.MIN_VALUE) { row.add(new Rect(start, y, x, y + 1)); start = Integer.MIN_VALUE; }
            }
            boolean same = !row.isEmpty() && row.size() == last.size();
            for (int i = 0; same && i < row.size(); i++) same = row.get(i).left == last.get(i).left && row.get(i).right == last.get(i).right;
            if (same) for (Rect r : last) r.bottom = y + 1;
            else { rects.addAll(row); last = row; }
        }
        return !rects.isEmpty();
    }
}

package android.app;

/** The home screen has a wallpaper; the lock screen has none of its own. */
public class WallpaperManager {
    public static int asked;
    public static WallpaperManager getInstance(android.content.Context c) { return new WallpaperManager(); }
    public WallpaperColors getWallpaperColors(int which) {
        asked++;
        if (which != 1) return null;
        WallpaperColors c = new WallpaperColors();
        /* One UI only tells the main colors, without the number of pixels. */
        c.all.put(0xffc85078, 0);
        c.all.put(0xff4a424e, 0);
        return c;
    }
}

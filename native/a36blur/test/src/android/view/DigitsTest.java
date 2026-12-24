package android.view;

import android.graphics.BlendModeColorFilter;
import android.widget.TextView;

/** The clock's digits stay visible while One UI holds the glass back. */
class DigitsTest {
    static class Digit extends TextView {
        Digit(int color) { getPaint().setColor(color); }
        public android.graphics.Path getPathForBlur() { return null; }
        int under() { return getPaint().filter == null ? 0 : ((BlendModeColorFilter) getPaint().filter).color; }
    }
    static final long WINDOW = 600;

    static void glass(boolean on) {
        if (on) TintTest.draw(WINDOW, ShapeTest.lifted(ShapeTest.clock("12", "Inter", 300, 100, 400), 0.5f));
        else TintTest.draw(WINDOW, TintTest.key(1, 0));
    }

    static void run() {
        TextView date = new TextView();
        Digit clear = new Digit(0x19ffeedd), strong = new Digit(0x80ffffff);
        WindowManagerGlobal.getInstance().mViews.add(new View());
        WindowManagerGlobal.getInstance().mViews.add(new ViewGroup(date, new ViewGroup(clear, strong)));

        glass(true);
        glass(false);
        TintTest.check(clear.under() == 0, "nothing known about the digits yet");
        TintTest.sleep(900);
        glass(true);
        TintTest.sleep(900);
        TintTest.check(clear.under() == 0 && clear.redraws == 0, "no color under the digits on glass");

        TintTest.draw(601, TintTest.card(1, 0));
        TintTest.check(clear.under() == 0, "another window does not matter");
        glass(false);
        TintTest.check(clear.under() == 0x7fffeedd && clear.redraws == 1, "color under clear digits without glass");
        TintTest.check(strong.under() == 0 && strong.redraws == 0, "digits that are visible keep their look");
        TintTest.check(date.getPaint().filter == null && date.redraws == 0, "other text keeps its look");
        glass(false);
        TintTest.check(clear.redraws == 1, "only once");
        glass(true);
        TintTest.check(clear.under() == 0 && clear.redraws == 2, "gone as soon as the glass is there");

        /* Another clock color, chosen while the clock is on screen. */
        clear.getPaint().setColor(0xa0ffffff);
        glass(false);
        glass(true);
        TintTest.sleep(1300);
        glass(false);
        TintTest.check(clear.under() == 0, "a stronger color needs no help");

        /* Another clock style makes new views. */
        clear.attached = strong.attached = false;
        Digit next = new Digit(0x19000000);
        WindowManagerGlobal.getInstance().mViews.set(1, new ViewGroup(next));
        glass(true);
        TintTest.sleep(900);
        glass(false);
        TintTest.check(next.under() == 0x7f000000, "new digits are found");
        glass(true);
        glass(false);
        TintTest.check(next.under() == 0x7f000000 && next.redraws == 3, "and work every time");
        System.out.println("digits ok");
    }
}

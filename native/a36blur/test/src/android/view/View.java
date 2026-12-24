package android.view;

public class View {
    public volatile boolean attached = true;
    public volatile int redraws;
    public boolean isAttachedToWindow() { return attached; }
    public void postInvalidate() { redraws++; }
}

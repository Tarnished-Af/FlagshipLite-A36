package android.view;

public class ViewGroup extends View {
    final View[] children;
    public ViewGroup(View... children) { this.children = children; }
    /** One more than there are, as when a view goes away meanwhile. */
    public int getChildCount() { return children.length + 1; }
    public View getChildAt(int i) { return i < children.length ? children[i] : null; }
}

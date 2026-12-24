package android.graphics; public class Path{public java.awt.Shape shape;public Path(){} public Path(java.awt.Shape s){shape=s;}
    /** Share of the path, x and y of each point. */
    public float[] approximate(float error) {
        if (shape == null) return new float[0];
        java.util.List<Float> l = new java.util.ArrayList<>();
        float[] c = new float[6];
        for (java.awt.geom.PathIterator i = shape.getPathIterator(null, error); !i.isDone(); i.next())
            if (i.currentSegment(c) != java.awt.geom.PathIterator.SEG_CLOSE) { l.add(0f); l.add(c[0]); l.add(c[1]); }
        float[] all = new float[l.size()];
        for (int i = 0; i < all.length; i++) all[i] = l.get(i);
        return all;
    }}

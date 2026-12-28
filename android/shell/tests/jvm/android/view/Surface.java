package android.view;

public final class Surface {
    public final int identity;
    public int releases;
    public Surface(android.graphics.SurfaceTexture texture) { this(0); }
    public void release() { releases++; }

    Surface(int identity) { this.identity = identity; }
}

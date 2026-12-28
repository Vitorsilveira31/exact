package android.graphics;

public final class SurfaceTexture {
    public int width, height;

    public void setDefaultBufferSize(int width, int height) {
        this.width = width;
        this.height = height;
    }
}

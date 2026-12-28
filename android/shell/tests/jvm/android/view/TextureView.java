package android.view;

import android.graphics.SurfaceTexture;

public class TextureView {
    public interface SurfaceTextureListener {
        void onSurfaceTextureAvailable(SurfaceTexture texture, int width, int height);
        void onSurfaceTextureSizeChanged(SurfaceTexture texture, int width, int height);
        boolean onSurfaceTextureDestroyed(SurfaceTexture texture);
        void onSurfaceTextureUpdated(SurfaceTexture texture);
    }
}

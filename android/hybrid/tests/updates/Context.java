package android.content;

import android.content.res.AssetManager;
import java.io.File;

/** Replaces the class of android.jar, whose constructor only throws. */
public class Context {
    public File cache;

    public Context getApplicationContext() {
        return this;
    }

    public AssetManager getAssets() {
        return new AssetManager();
    }

    public File getCacheDir() {
        return cache;
    }
}

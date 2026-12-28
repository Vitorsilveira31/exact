package android.content.res;

import java.io.File;

public record AssetManager(File root) {
    public java.io.InputStream open(String name) throws java.io.IOException {
        return new java.io.FileInputStream(new File(root, name));
    }
}

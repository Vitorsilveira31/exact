package android.content.res;

import java.io.ByteArrayInputStream;
import java.io.IOException;
import java.io.InputStream;

/** An APK in which every file holds its own name, except one that is absent and one that cannot be read. */
public final class AssetManager {
    public String damaged = "damaged";

    public InputStream open(String name) throws IOException {
        if (name.equals("absent")) throw new IOException(name);
        if (name.equals(damaged)) return new InputStream() {
            @Override public int read() throws IOException {
                throw new IOException(name);
            }
        };
        return new ByteArrayInputStream(("APK " + name).getBytes());
    }
}

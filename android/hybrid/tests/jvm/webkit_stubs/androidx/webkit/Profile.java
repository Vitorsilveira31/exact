package androidx.webkit;

import android.webkit.CookieManager;
import android.webkit.WebStorage;

public class Profile {
    /** The profile whose data was last asked for. The platform's stores stand for those of all. */
    public static String asked;
    private final String name;
    Profile(String name) { this.name = name; }
    public String getName() { return name; }
    public CookieManager getCookieManager() {
        asked = name;
        return CookieManager.getInstance();
    }
    public WebStorage getWebStorage() {
        asked = name;
        return WebStorage.getInstance();
    }
}

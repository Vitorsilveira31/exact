package androidx.webkit;

public class WebViewFeature {
    public static final String MULTI_PROFILE = "MULTI_PROFILE";
    public static final String WEB_MESSAGE_LISTENER = "WEB_MESSAGE_LISTENER";
    public static final String DOCUMENT_START_SCRIPT = "DOCUMENT_START_SCRIPT";
    /** What the installed WebView lacks. */
    public static String missing = "";
    public static boolean isFeatureSupported(String feature) { return !missing.equals(feature); }
}

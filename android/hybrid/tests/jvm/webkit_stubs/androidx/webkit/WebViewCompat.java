package androidx.webkit;

import android.net.Uri;
import android.webkit.WebView;
import java.util.Set;

public class WebViewCompat {
    public interface WebMessageListener {
        void onPostMessage(WebView view, WebMessageCompat message, Uri origin, boolean main, JavaScriptReplyProxy reply);
    }
    public static String profile;
    public static Set<String> origins;
    public static Set<String> scripted;
    public static WebMessageListener listener;

    public static void setProfile(WebView view, String name) {
        // The platform refuses a profile once the view has gone somewhere.
        if (view.getUrl() != null) throw new IllegalStateException();
        profile = name;
    }
    public static void addWebMessageListener(WebView view, String object, Set<String> rules, WebMessageListener heard) {
        origins = rules;
        listener = heard;
    }
    public static Object addDocumentStartJavaScript(WebView view, String script, Set<String> rules) {
        return scripted = rules;
    }
}

package android.webkit;

import android.content.Context;
import android.view.MotionEvent;
import android.view.ViewGroup;
import java.util.ArrayList;

public class WebView extends ViewGroup {
    private final WebSettings settings = new WebSettings();
    private final ArrayList<String> entries = new ArrayList<>();
    private WebViewClient client;
    private WebChromeClient chrome;
    private String title;
    public class WebViewTransport {
        private WebView window;
        public void setWebView(WebView view) { window = view; }
        public WebView getWebView() { return window; }
    }
    private int index = -1;

    public WebView(Context context) { super(context); }
    public WebSettings getSettings() { return settings; }
    public void setWebViewClient(WebViewClient client) { this.client = client; }
    public WebViewClient getWebViewClient() { return client; }
    public void setWebChromeClient(WebChromeClient chrome) { this.chrome = chrome; }
    public WebChromeClient getWebChromeClient() { return chrome; }
    public void loadUrl(String url) {
        if (url.equals(getUrl())) return;
        entries.subList(index + 1, entries.size()).clear();
        entries.add(url);
        index++;
    }
    public String getUrl() { return index < 0 ? null : entries.get(index); }
    public String getTitle() { return title; }
    public void setTitle(String title) { this.title = title; }
    public boolean canGoBack() { return canGoBackOrForward(-1); }
    public boolean canGoForward() { return canGoBackOrForward(1); }
    public boolean canGoBackOrForward(int steps) {
        return index + steps >= 0 && index + steps < entries.size();
    }
    public void goBackOrForward(int steps) { index += steps; }
    public int reloadsForTest;
    public void reload() { reloadsForTest++; }
    public void onPause() {}
    public void stopLoading() {}
    public boolean destroyedForTest;
    public void destroy() { index = -1; destroyedForTest = true; }

    /** The height of the document at a width of 100 px. It is half as tall at twice the width. */
    public int documentForTest;
    public int scrolledForTest;
    public final ArrayList<MotionEvent> touchesForTest = new ArrayList<>();
    @Override
    protected void onMeasure(int widthSpec, int heightSpec) {
        boolean content = getLayoutParams().height == LayoutParams.WRAP_CONTENT
                && MeasureSpec.getMode(heightSpec) == MeasureSpec.UNSPECIFIED;
        int width = MeasureSpec.getSize(widthSpec);
        setMeasuredDimension(width, content ? documentForTest * 100 / width : MeasureSpec.getSize(heightSpec));
    }
    @Override
    public boolean canScrollVertically(int direction) {
        return direction > 0 ? getMeasuredHeight() - scrolledForTest > getHeight() : scrolledForTest > 0;
    }
    @Override
    public boolean dispatchTouchEvent(MotionEvent event) {
        touchesForTest.add(MotionEvent.obtain(event));
        return true;
    }
}

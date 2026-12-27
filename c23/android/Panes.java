package dev.exact.c23;

import android.app.Activity;
import android.app.Dialog;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Typeface;
import android.text.TextUtils;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.Window;
import android.view.inputmethod.EditorInfo;
import android.webkit.ConsoleMessage;
import android.webkit.WebChromeClient;
import android.webkit.WebResourceRequest;
import android.webkit.WebResourceResponse;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.widget.Button;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.HorizontalScrollView;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.ByteArrayInputStream;
import java.util.ArrayList;
import org.json.JSONException;
import org.json.JSONObject;
import org.json.JSONTokener;
import static dev.exact.c23.Native.decode;
import static java.nio.charset.StandardCharsets.UTF_8;

/** Closed, bundled documents for the two WebView examples. Android never
 * opens the declared fixture server. No JavaScript object exposes the host. */
final class Panes {
    static final String BASE = "http://127.0.0.1:8080";
    static final String LOCAL = "https://exact.invalid";
    private final Activity activity;
    private final Forma style;
    private final Runnable refresh;
    private boolean destroyed;
    Page reference, form;
    Desk article;
    private int formNode;

    Panes(Activity activity, Forma style, Runnable refresh) {
        this.activity = activity;
        this.style = style;
        this.refresh = refresh;
    }

    private int dp(int n) { return Math.round(n * activity.getResources().getDisplayMetrics().density); }

    private static String html(String path) {
        return decode(Native.page(path.getBytes(UTF_8)));
    }

    View create(int i) {
        if (Native.kind(i) == Native.ROW && i + 1 < Native.count() && Native.kind(i+1) == Native.BUTTON)
            return new Orientation.Wrap(activity, 0);
        String src = style.prop(i, "src");
        if (!src.startsWith(BASE + "/")) return null;
        String path = src.substring(BASE.length());
        if (html(path).isEmpty()) throw new IllegalStateException("Missing bundled page " + path);
        switch (decode(Native.tag(i))) {
            case "reference-page":
                return viewport(reference = new Page(path, false, null));
            case "check-page":
                formNode = i;
                return viewport(form = new Page(path, true, null));
            case "article-pane":
                return article = new Desk(i, path);
            default: return null;
        }
    }

    private FrameLayout viewport(Page page) {
        FrameLayout frame = new FrameLayout(activity);
        frame.addView(page, -1, -1);
        return frame;
    }

    private void report(int node, int kind, String value) {
        if (destroyed || value.getBytes(UTF_8).length >= 4096) return;
        Native.clock();
        if (Native.event(node, kind, value.getBytes(UTF_8)) != 0) refresh.run();
    }

    boolean effect(String kind, JSONObject args) throws JSONException {
        String target = args.optString("target");
        if (form != null && target.equals(decode(Native.domId(formNode)))) {
            form.act(kind, args.getString("selector"), args.optString("text"));
            return true;
        }
        if (article != null && target.equals(decode(Native.domId(article.node)))) {
            article.action(kind);
            return true;
        }
        return false;
    }

    void destroy() {
        destroyed = true;
        if (reference != null) reference.dispose();
        if (form != null) form.dispose();
        if (article != null) article.close();
    }

    final class Page extends WebView {
        final Desk desk;
        final ArrayList<String> history = new ArrayList<>();
        int index = -1;
        boolean ready, pending, disposed;
        int serial;
        String title = "", source = "";

        @SuppressWarnings("SetJavaScriptEnabled")
        Page(String path, boolean automated, Desk desk) {
            super(activity);
            this.desk = desk;
            var settings = getSettings();
            settings.setAllowContentAccess(false);
            settings.setAllowFileAccess(false);
            settings.setBlockNetworkLoads(true);
            settings.setJavaScriptEnabled("/".equals(path) || "/index.html".equals(path));
            settings.setJavaScriptCanOpenWindowsAutomatically(false);
            settings.setSupportMultipleWindows(false);
            settings.setUseWideViewPort(false);
            settings.setGeolocationEnabled(false);
            setWebViewClient(new WebViewClient() {
                @Override public WebResourceResponse shouldInterceptRequest(WebView v, WebResourceRequest request) {
                    return new WebResourceResponse("text/plain", "UTF-8", new ByteArrayInputStream(new byte[0]));
                }
                @Override public boolean shouldOverrideUrlLoading(WebView v, WebResourceRequest request) {
                    if (request.isForMainFrame()) follow(request.getUrl().toString());
                    return true;
                }
                @Override public void onPageFinished(WebView v, String url) {
                    if (disposed || !url.equals(LOCAL + path())) return;
                    ready = true;
                    if (automated) evaluateJavascript(NOTICES, null);
                    if (desk != null && desk.current() == Page.this) desk.update();
                }
            });
            if (automated) setWebChromeClient(new WebChromeClient() {
                @Override public boolean onConsoleMessage(ConsoleMessage message) {
                    String value = message.message();
                    if (ready && !disposed && value.startsWith("exact-notice:") && value.length() <= 525)
                        report(formNode, 131072, value.substring(13));
                    return true;
                }
            });
            go(path);
        }

        String path() { return history.get(index); }

        void follow(String url) {
            if (disposed || desk == null || !url.startsWith(LOCAL + "/")) return;
            String path = url.substring(LOCAL.length());
            if (path.equals("/shore.html")) desk.open(path);
            else if (path.equals("/article.html")) go(path);
        }

        private void go(String path) {
            while (history.size() > index + 1) history.remove(history.size() - 1);
            history.add(path);
            navigate(1);
        }

        void navigate(int delta) {
            int to = index + delta;
            if (to < 0 || to >= history.size()) return;
            index = to;
            ready = pending = false;
            serial++;
            source = html(path());
            int start = source.indexOf("<title>"), end = source.indexOf("</title>");
            title = start >= 0 && end > start ? source.substring(start+7, end) : "Article";
            String content = source.replace("<link rel=\"stylesheet\" href=\"notes.css\">",
                    "<style>" + html("/notes.css") + "</style>");
            String address = LOCAL + path();
            loadDataWithBaseURL(address, content, "text/html", "UTF-8", address);
            if (desk != null && desk.current() == this) desk.update();
        }

        void act(String operation, String selector, String text) {
            if (!ready || pending || disposed || !selector.matches("#[A-Za-z0-9_-]{1,127}")
                    || text.getBytes(UTF_8).length > 512) return;
            if (!operation.equals("read") && !operation.equals("type") && !operation.equals("click")) return;
            int task = serial;
            pending = true;
            String args = JSONObject.quote(operation) + "," + JSONObject.quote(selector.substring(1))
                    + "," + JSONObject.quote(text) + "," + JSONObject.quote(LOCAL + path());
            evaluateJavascript(ACTION + "(" + args + ")", json -> {
                if (disposed || task != serial) return;
                pending = false;
                Object reply = null;
                try {
                    if (json != null) reply = new JSONTokener(json).nextValue();
                } catch (JSONException ignored) {}
                report(formNode, 65536, reply instanceof String ? (String)reply : "Form action failed");
            });
        }

        void dispose() {
            disposed = true;
            serial++;
            stopLoading();
            if (getParent() != null) ((ViewGroup)getParent()).removeView(this);
            destroy();
        }
    }

    // The form page has no network access and can only run the original
    // embedded script. Trust only this window's own postMessage notices.
    private static final String NOTICES = "(()=>{if(window.exactListening)return;window.exactListening=true;"
            + "const sent=[];window.addEventListener('message',event=>{if(!event.isTrusted||event.source!==window"
            + "||event.origin!==location.origin||typeof event.data!=='string'||event.data.length>512)return;"
            + "const now=performance.now();if(sent.length===8){if(now-sent[0]<1000)return;sent.shift()}"
            + "sent.push(now);console.log('exact-notice:'+event.data)})})()";

    private static final String ACTION = "((operation,id,value,source)=>{if(location.href!==source)return 'Page changed';"
            + "if(operation!=='read'&&navigator.userActivation.isActive)return 'Wait for user activation to end';"
            + "const node=document.getElementById(id);"
            + "if(operation==='type'&&node instanceof HTMLInputElement&&node.type==='text'&&!node.readOnly"
            + "&&node.matches(':enabled')&&node.autocomplete==='off'){node.value=value;"
            + "node.dispatchEvent(new Event('input',{bubbles:true}));return 'Typed'}"
            + "if(operation==='click'&&node instanceof HTMLButtonElement&&node.type==='button'"
            + "&&node.matches(':enabled')){node.click();return 'Clicked'}"
            + "if(operation==='read'&&node instanceof HTMLElement&&node.getClientRects().length)"
            + "return node.innerText.slice(0,4096);return 'Unsupported target'})";

    final class Desk extends FrameLayout {
        final int node;
        final String home;
        final ArrayList<Page> pages = new ArrayList<>();
        final LinearLayout box = new LinearLayout(activity), tabs = new LinearLayout(activity);
        final FrameLayout viewport = new FrameLayout(activity);
        final ImageView snapshot = new ImageView(activity);
        final TextView source = new TextView(activity), address = new TextView(activity);
        final ScrollView inspector = new ScrollView(activity);
        final EditText find = new EditText(activity);
        final Button add, remove, back, forward;
        int selected = -1;
        Dialog dialog;
        boolean hidden;

        Desk(int node, String path) {
            super(activity);
            this.node = node;
            home = path;
            box.setOrientation(LinearLayout.VERTICAL);
            addView(box, -1, -1);
            LinearLayout row = new LinearLayout(activity);
            HorizontalScrollView choices = new HorizontalScrollView(activity);
            choices.addView(tabs);
            row.addView(choices, new LinearLayout.LayoutParams(0, -1, 1));
            add = button(row, "+", "New tab", () -> open(home));
            remove = button(row, "×", "Close tab", this::closeTab);
            box.addView(row, -1, dp(40));
            row = new LinearLayout(activity);
            back = button(row, "‹", "Back", () -> current().navigate(-1));
            forward = button(row, "›", "Forward", () -> current().navigate(1));
            button(row, "↻", "Reload", () -> current().navigate(0));
            address.setSingleLine();
            address.setEllipsize(TextUtils.TruncateAt.MIDDLE);
            address.setGravity(Gravity.CENTER_VERTICAL);
            address.setTextSize(12);
            row.addView(address, new LinearLayout.LayoutParams(0, -1, 1));
            find.setHint("Find");
            find.setTextSize(13);
            find.setSingleLine();
            find.setImeOptions(EditorInfo.IME_ACTION_SEARCH);
            find.setOnEditorActionListener((v, a, e) -> {
                current().findAllAsync(find.getText().toString());
                return true;
            });
            row.addView(find, dp(88), -1);
            box.addView(row, -1, dp(40));
            box.addView(viewport, new LinearLayout.LayoutParams(-1, 0, 1));
            source.setTypeface(Typeface.MONOSPACE);
            source.setTextSize(12);
            source.setTextIsSelectable(true);
            inspector.addView(source);
            inspector.setVisibility(GONE);
            box.addView(inspector, -1, dp(110));
            open(path);
        }

        private Button button(LinearLayout row, String text, String name, Runnable action) {
            Button b = new Button(activity);
            b.setAllCaps(false);
            b.setText(text);
            b.setTextSize(13);
            b.setPadding(dp(4), 0, dp(4), 0);
            b.setContentDescription(name);
            b.setOnClickListener(v -> action.run());
            row.addView(b, row == tabs ? -2 : dp(32), -1);
            return b;
        }

        Page current() { return selected < 0 ? null : pages.get(selected); }

        void open(String path) {
            if (pages.size() >= 4) {
                status("Close a tab before opening another article");
                return;
            }
            Page page = new Page(path, false, this);
            page.setFindListener((active, total, done) -> {
                if (done && page == current()) status(total > 0 ? "Match found" : "No match");
            });
            pages.add(page);
            select(pages.size() - 1);
        }

        void select(int i) {
            selected = i;
            hidden = false;
            live();
            update();
        }

        void update() {
            tabs.removeAllViews();
            for (Page page : pages) {
                var btn = button(tabs, page.title, page.title, () -> select(pages.indexOf(page)));
                btn.setSelected(page == current());
            }
            add.setEnabled(pages.size() < 4);
            remove.setEnabled(pages.size() > 1);
            back.setEnabled(current().index > 0);
            forward.setEnabled(current().index + 1 < current().history.size());
            address.setText(BASE + current().path());
            source.setText(current().source);
            if (current().ready) status(current().title);
        }

        private void closeTab() {
            if (pages.size() == 1) return;
            pages.remove(selected).dispose();
            select(Math.min(selected, pages.size() - 1));
        }

        private void status(String value) { report(node, 65536, value); }

        private void live() {
            viewport.removeAllViews();
            snapshot.setImageDrawable(null);
            current().setVisibility(hidden ? INVISIBLE : VISIBLE);
            viewport.addView(current(), -1, -1);
        }

        private void capture() {
            if (snapshot.getParent() != null) {
                live();
                status("Live article");
                return;
            }
            int w = viewport.getWidth(), h = viewport.getHeight();
            if (hidden || w <= 0 || h <= 0 || (long)w*h > 8388608L) {
                status("Snapshot unavailable");
                return;
            }
            Bitmap copy = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888);
            viewport.draw(new Canvas(copy));
            snapshot.setImageBitmap(copy);
            viewport.removeAllViews();
            viewport.addView(snapshot, -1, -1);
            status("Snapshot. Compare again to return to the live article.");
        }

        private void dock() {
            if (dialog == null) return;
            Dialog old = dialog;
            dialog = null;
            ((ViewGroup)box.getParent()).removeView(box);
            addView(box, -1, -1);
            old.dismiss();
        }

        private void detach() {
            removeView(box);
            dialog = new Dialog(activity);
            dialog.requestWindowFeature(Window.FEATURE_NO_TITLE);
            dialog.setContentView(box);
            dialog.setOnCancelListener(d -> {
                dock();
                status("Article docked");
            });
            dialog.show();
            dialog.getWindow().setLayout(-1, -1);
        }

        void action(String kind) {
            switch (kind) {
                case "focus":
                    hidden = false;
                    live();
                    current().requestFocus();
                    break;
                case "toggle":
                    hidden = !hidden;
                    live();
                    if (hidden) dock();
                    status(hidden ? "Article hidden" : "Article visible");
                    break;
                case "inspect":
                    // Keep inspection local to this pane. WebView's remote
                    // debugging switch is process-wide and exposes other pages.
                    inspector.setVisibility(inspector.getVisibility() == VISIBLE ? GONE : VISIBLE);
                    status(inspector.getVisibility() == VISIBLE ? "Web Inspector enabled" : "Web Inspector disabled");
                    break;
                case "float":
                    if (dialog == null) detach();
                    else dock();
                    status(dialog != null ? "Article floating" : "Article docked");
                    break;
                case "capture":
                    capture();
                    break;
            }
        }

        void close() {
            dock();
            for (Page page : pages) page.dispose();
            pages.clear();
            snapshot.setImageDrawable(null);
        }
    }
}

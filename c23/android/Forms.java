package dev.exact.c23;

import android.app.Activity;
import android.view.Gravity;
import android.view.View;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.TextView;
import static dev.exact.c23.Native.decode;

final class Forms {
    static final String ORIGIN = "http://127.0.0.1:43189";
    private final Activity activity;
    private final View[] views;
    private final Forma style;
    private final float density;
    private final String[] visits;

    Forms(Activity activity, View[] views, Forma style) {
        this.activity = activity;
        this.views = views;
        this.style = style;
        density = activity.getResources().getDisplayMetrics().density;
        visits = new String[views.length];
    }

    static boolean allowed(String method, String path, byte[] body) {
        boolean item = path.matches("/api/items/[0-9]{1,20}");
        if ("GET".equals(method)) return body.length == 0 && (item || path.equals("/api/items"));
        return "PATCH".equals(method) && item && body.length > 0 && body.length <= Native.MAX_RESPONSE;
    }

    private int dp(int n) { return Math.round(n * density); }
    private String tag(int i) { return decode(Native.tag(i)); }

    View create(int i) {
        if ("auto".equals(style.prop(i, "overflow-y"))) {
            var page = new Orientation.Scroller(activity);
            page.content.setPadding(dp(16), dp(12), dp(16), dp(16));
            return page;
        }
        String tag = tag(i);
        if (!tag.equals("header") && !tag.equals("label") && !tag.equals("dl")) return null;
        LinearLayout row = new LinearLayout(activity);
        row.setOrientation(LinearLayout.HORIZONTAL);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setMinimumHeight(dp(52));
        return row;
    }

    boolean stretch(int i, int parent) {
        if (views[parent] instanceof Material.NavigationBar) return true;
        if (i != parent + 1) return false;
        return "label".equals(tag(parent)) || "dl".equals(tag(parent))
                || views[parent] instanceof Material.RichButton;
    }

    void attach(int i, View v) {
        int p = Native.parent(i);
        if (p < 0) return;
        if ("section".equals(tag(p))) {
            v.setMinimumHeight(dp(52));
            v.setPadding(dp(12), dp(8), dp(12), dp(8));
        }
        if ("label".equals(tag(p)) && (Native.kind(i) == Native.TOGGLE || "select".equals(tag(i)))) {
            v.setId(View.generateViewId());
            views[p + 1].setLabelFor(v.getId());
            views[p].setOnClickListener(label -> v.performClick());
        }
        if (v instanceof TextView && "dd".equals(tag(p))) ((TextView)v).setGravity(Gravity.END);
        if (v instanceof EditText && style.has(i, "aria-invalid")) {
            v.setAccessibilityDelegate(new View.AccessibilityDelegate() {
                @Override public void onInitializeAccessibilityNodeInfo(View host,
                        android.view.accessibility.AccessibilityNodeInfo info) {
                    super.onInitializeAccessibilityNodeInfo(host, info);
                    info.setContentInvalid("true".equals(style.prop(i, "aria-invalid")));
                }
            });
        }
    }

    void update(int i, View view) {
        if (view instanceof EditText && style.has(i, "readonly")) {
            boolean locked = "true".equals(style.prop(i, "readonly")) || Native.disabled(i) != 0;
            view.setFocusable(!locked);
            view.setFocusableInTouchMode(!locked);
            ((EditText)view).setCursorVisible(!locked);
        } else if (view instanceof Orientation.Scroller) {
            String visit = decode(Native.navKey(i));
            if (!visit.equals(visits[i])) {
                visits[i] = visit;
                view.scrollTo(0, 0);
            }
        }
        if (view instanceof TextView && "status".equals(decode(Native.role(i))))
            view.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_POLITE);
        if (view instanceof Material.RichButton) ((Material.RichButton)view).setGravity(Gravity.CENTER_VERTICAL);
    }
}

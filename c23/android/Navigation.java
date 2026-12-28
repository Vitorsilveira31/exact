package dev.exact.c23;

import android.app.Dialog;
import android.graphics.Color;
import android.graphics.Insets;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.drawable.ShapeDrawable;
import android.graphics.drawable.shapes.PathShape;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.Window;
import android.view.WindowInsets;
import android.widget.ImageView;
import android.widget.ScrollView;
import java.util.HashMap;

import static android.view.ViewGroup.LayoutParams.MATCH_PARENT;
import static android.view.ViewGroup.LayoutParams.WRAP_CONTENT;
import static dev.exact.c23.Native.decode;

// C owns the path, the stack and the authored navigation action. This
// presenter handles the Android window, bar, insets and sheet sizing.
final class Navigation {
    private final Main main;
    private final ScrollView page;
    private final View[] views;
    private final Forma forma;
    private final Material material;
    private final HashMap<Integer, Material.TopBar> headers = new HashMap<>();
    private Insets safe = Insets.NONE;
    private int ime;
    private Dialog dialog;
    private boolean expanded;
    private float grabY;

    Navigation(Main main, ScrollView page, View[] views, Forma forma, Material material) {
        this.main = main;
        this.page = page;
        this.views = views;
        this.forma = forma;
        this.material = material;
        page.setOnApplyWindowInsetsListener((v, system) -> {
            safe = system.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
            ime = system.getInsets(WindowInsets.Type.ime()).bottom;
            sync();
            return system;
        });
    }

    private int dp(float n) { return Math.round(main.getResources().getDisplayMetrics().density * n); }

    final class Status extends ImageView {
        Status() {
            super(main);
            // sf/checkmark.circle uses the select glyph from kernel/tables/schema.json.
            Path path = new Path();
            Svg.pathData(path, "M21 12a9 9 0 1 1-18 0 9 9 0 0 1 18 0ZM8 12l3 3 5-6");
            ShapeDrawable glyph = new ShapeDrawable(new PathShape(path, 24, 24));
            glyph.setIntrinsicWidth(dp(16));
            glyph.setIntrinsicHeight(dp(16));
            Paint paint = glyph.getPaint();
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeWidth(2);
            paint.setStrokeCap(Paint.Cap.ROUND);
            paint.setStrokeJoin(Paint.Join.ROUND);
            setImageDrawable(glyph);
        }
    }

    // Resolve the inset expressions against the space still occupied by
    // system bars inside this viewport. A transparent header overlays its
    // scroll view, and contributes its height to that view's top inset.
    private int top(int node, int inset) {
        String value = forma.prop(node, "padding-top");
        if (!value.contains("safe-area-inset-top")) return dp(Forma.number(value));
        if (value.startsWith("max(")) {
            int comma = value.indexOf(',');
            if (comma > 4) return Math.max(inset, dp(Forma.number(value.substring(4, comma))));
        }
        return inset;
    }

    private void bar(Material.TopBar header, int i, int modal) {
        int route = Native.parent(i);
        String appearance = forma.prop(route, "navigationBar");
        boolean transparent = appearance.equals("transparent");
        String background = forma.prop(i, "background-color");
        header.setVisibility(appearance.equals("none") ? View.GONE : View.VISIBLE);
        header.update(Native.canBack() != 0 && (modal < 0 || modal == route));
        header.setTranslationZ(transparent ? dp(1) : 0);
        header.setBackgroundColor(transparent ? Color.TRANSPARENT : background.isEmpty()
                ? material.surface : forma.color(i, background));
        if (headers.put(route, header) != null || !(views[route] instanceof Orientation.Panel)) return;
        header.setOnClickListener(v -> toggle());
        header.setOnTouchListener((v, event) -> {
            if (event.getActionMasked() == MotionEvent.ACTION_DOWN) {
                grabY = event.getRawY();
                return true;
            }
            if (event.getActionMasked() == MotionEvent.ACTION_UP) {
                float dy = event.getRawY() - grabY;
                if (Math.abs(dy) < dp(24)) v.performClick();
                else if (dy > 0 && !expanded) main.onBackPressed();
                else if ((dy < 0) != expanded) toggle();
            }
            return true;
        });
    }

    private void toggle() {
        expanded = !expanded;
        sheet(Native.modal());
    }

    private void sheet(int modal) {
        if (modal < 0 || !(views[modal] instanceof Orientation.Panel)) {
            dialog = null;
            return;
        }
        Orientation.Panel panel = (Orientation.Panel)views[modal];
        if (!panel.routed || panel.dialog == null) return;
        if (dialog != panel.dialog) {
            dialog = panel.dialog;
            expanded = false;
        }
        String detents = decode(Native.detents());
        Window w = dialog.getWindow();
        int screen = main.getWindowManager().getCurrentWindowMetrics().getBounds().height();
        int available = Math.max(1, screen - safe.top - Math.max(safe.bottom, ime));
        boolean ignore = forma.prop(modal, "-exact-safe-area-ignore").contains("container bottom");
        int height = expanded ? available : detents.startsWith("medium") ? available / 2 : WRAP_CONTENT;
        if (w.getAttributes().height != height) w.setLayout(MATCH_PARENT, height);
        int bottom = ignore ? 0 : safe.bottom;
        panel.setPadding(0, 0, 0, bottom);
        Material.TopBar bar = headers.get(modal);
        if (bar != null) bar.setStateDescription(expanded ? "Expanded" : "Collapsed");
    }

    void sync() {
        boolean cover = "cover".equals(forma.prop(0, "viewport-fit"));
        page.setPadding(cover ? 0 : safe.left, cover ? 0 : safe.top, cover ? 0 : safe.right,
                Math.max(cover ? 0 : safe.bottom, ime));
        int modal = Native.modal();
        for (int i = 1; i < views.length; i++) {
            View view = views[i];
            if (view == null || Native.visible(i) == 0) continue;
            if (view instanceof Status) ((Status)view).setColorFilter(forma.foregroundColor(i));
            if (view instanceof Material.TopBar) bar((Material.TopBar)view, i, modal);
            if (forma.has(i, "height") && Native.height(i) > 0 && view.getLayoutParams() != null) {
                ViewGroup.LayoutParams lp = view.getLayoutParams();
                int height = dp(Native.height(i));
                if (lp.height != height) {
                    lp.height = height;
                    view.setLayoutParams(lp);
                }
            }
            int inset = cover ? safe.top : 0;
            if (view instanceof Orientation.Scroller) {
                int route = Native.parent(i);
                Material.TopBar bar = headers.get(route);
                boolean overlay = bar != null && forma.prop(route, "navigationBar").equals("transparent");
                int shift = overlay ? bar.getMinimumHeight() : 0;
                inset += shift;
                var lp = (ViewGroup.MarginLayoutParams)view.getLayoutParams();
                if (lp.topMargin != -shift) {
                    lp.topMargin = -shift;
                    view.setLayoutParams(lp);
                }
                view.setVerticalScrollBarEnabled(!forma.simpleColors && !"none".equals(forma.prop(i, "scrollbar-width")));
                ((Orientation.Scroller)view).setClipToPadding(!overlay);
            }
            if (forma.has(i, "padding-top")) {
                view.setPadding(view.getPaddingLeft(), top(i, inset), view.getPaddingRight(), view.getPaddingBottom());
            }
        }
        sheet(modal);
    }
}

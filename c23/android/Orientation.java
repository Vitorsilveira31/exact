package dev.exact.c23;

import android.app.Activity;
import android.app.Dialog;
import android.content.Context;
import android.content.pm.PackageManager;
import android.graphics.Canvas;
import android.graphics.Path;
import android.graphics.drawable.GradientDrawable;
import android.os.Build;
import android.view.Display;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.Window;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.FrameLayout;
import android.widget.ScrollView;
import java.util.ArrayList;

import static android.content.pm.ActivityInfo.*;
import static android.view.ViewGroup.LayoutParams.MATCH_PARENT;
import static android.view.ViewGroup.LayoutParams.WRAP_CONTENT;
import static android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON;

// Mirrors host/android/canvas/.../Orientation.kt. C resolves the holders
// (including hidden routes and conflicting words). Android intersects that
// answer with the device's rotation and the manifest's allowed orientations.
final class Orientation {
    private final Activity activity;
    private final Material material;
    private final Runnable up;
    private final int manifest;
    private final ArrayList<Panel> panels = new ArrayList<>();
    private Panel active;

    Orientation(Activity activity, Material material, Runnable up) {
        this.activity = activity;
        this.material = material;
        this.up = up;
        manifest = manifestOrientation(activity);
    }

    // A recreated Activity can still carry the previous instance's lock.
    @SuppressWarnings("deprecation")
    private static int manifestOrientation(Activity activity) {
        try {
            return activity.getPackageManager().getActivityInfo(activity.getComponentName(), 0).screenOrientation;
        } catch (PackageManager.NameNotFoundException e) {
            return activity.getRequestedOrientation();
        }
    }

    private int allowed(int natural) {
        if (manifest == SCREEN_ORIENTATION_PORTRAIT) return 1;
        if (manifest == SCREEN_ORIENTATION_REVERSE_PORTRAIT) return 2;
        if (manifest == SCREEN_ORIENTATION_USER_PORTRAIT || manifest == SCREEN_ORIENTATION_SENSOR_PORTRAIT)
            return 3;
        if (manifest == SCREEN_ORIENTATION_LANDSCAPE) return 4;
        if (manifest == SCREEN_ORIENTATION_REVERSE_LANDSCAPE) return 8;
        if (manifest == SCREEN_ORIENTATION_USER_LANDSCAPE || manifest == SCREEN_ORIENTATION_SENSOR_LANDSCAPE)
            return 12;
        if (manifest == SCREEN_ORIENTATION_NOSENSOR) return natural;
        return 15;
    }

    @SuppressWarnings("deprecation")
    private int requested(int lock) {
        if (lock <= 0) return manifest;
        // A lock may arrive before the decor is attached to a display.
        Display display = activity.getWindow().getDecorView().getDisplay();
        if (display == null) display = activity.getWindowManager().getDefaultDisplay();
        int rotation = display == null ? 0 : display.getRotation();
        Display.Mode mode = display == null ? null : display.getMode();
        boolean portrait = mode == null || mode.getPhysicalHeight() >= mode.getPhysicalWidth();
        int natural = portrait ? 1 : 4;
        int set = lock & 15;
        if ((lock & 32) != 0) set &= natural;
        if ((lock & 16) != 0) {
            int[] order = portrait ? new int[]{1, 4, 2, 8} : new int[]{4, 1, 8, 2};
            return (set & order[rotation & 3]) == 0 ? manifest : SCREEN_ORIENTATION_LOCKED;
        }
        if (Build.VERSION.SDK_INT >= 36
                && activity.getResources().getConfiguration().smallestScreenWidthDp >= 600) return manifest;
        int bits = allowed(natural);
        set &= bits;
        if (set == bits || set == 0) return manifest;
        switch (set) {
            case 1: return SCREEN_ORIENTATION_PORTRAIT;
            case 2: return SCREEN_ORIENTATION_REVERSE_PORTRAIT;
            case 3: return SCREEN_ORIENTATION_SENSOR_PORTRAIT;
            case 4: return SCREEN_ORIENTATION_LANDSCAPE;
            case 8: return SCREEN_ORIENTATION_REVERSE_LANDSCAPE;
            case 12: return SCREEN_ORIENTATION_SENSOR_LANDSCAPE;
            default: return SCREEN_ORIENTATION_FULL_USER;
        }
    }

    private static void wake(Window window, boolean on) {
        if (((window.getAttributes().flags & FLAG_KEEP_SCREEN_ON) != 0) == on) return;
        if (on) window.addFlags(FLAG_KEEP_SCREEN_ON);
        else window.clearFlags(FLAG_KEEP_SCREEN_ON);
    }

    void sync(View[] views) {
        int value = requested(Native.orientation());
        if (activity.getRequestedOrientation() != value) activity.setRequestedOrientation(value);
        boolean awake = Native.wake() != 0;
        wake(activity.getWindow(), awake);
        int node = Native.dialog();
        if (node < 0) node = Native.modal();
        active = node < 0 ? null : (Panel) views[node];
        // Retain the sheet below another sheet. If Android recreated the
        // Activity, present the active sheet last so it receives Back.
        for (Panel panel : panels) {
            if (panel.getVisibility() != View.VISIBLE) close(panel);
            else if (panel != active && panel.dialog == null) show(panel);
        }
        if (active != null && active.dialog == null) show(active);
        if (active != null && Native.height(node) > 0 && active.overlay != null) {
            int height = dp(Native.height(node));
            active.setMinimumHeight(height);
            ViewGroup.LayoutParams lp = active.overlay.getLayoutParams();
            if (lp.height != height) {
                lp.height = height;
                active.overlay.setLayoutParams(lp);
            }
        }
        for (Panel panel : panels)
            if (panel.dialog != null) wake(panel.dialog.getWindow(), awake);
    }

    private int dp(int value) {
        return Math.round(value * activity.getResources().getDisplayMetrics().density);
    }

    private void show(Panel panel) {
        Dialog dialog = new Dialog(activity) {
            // Give the Contract's cancel handler a chance to prevent the
            // dismissal. sync() removes the window after a committed close.
            @Override public void cancel() {
                if (panel == active && this == panel.dialog) up.run();
                else super.cancel();
            }
        };
        panel.dialog = dialog;
        if (panel.getContentDescription() != null && panel.alert) {
            dialog.setTitle(panel.getContentDescription());
            panel.setPadding(dp(24), dp(16), dp(24), dp(20));
        } else dialog.requestWindowFeature(Window.FEATURE_NO_TITLE);
        dialog.setOwnerActivity(activity);
        dialog.setCanceledOnTouchOutside(true);
        Window window = dialog.getWindow();
        GradientDrawable surface = new GradientDrawable();
        surface.setColor(material.surface);
        float r = dp(28);
        if (panel.sheet) {
            window.setGravity(Gravity.BOTTOM);
            surface.setCornerRadii(new float[]{r, r, r, r, 0, 0, 0, 0});
        } else surface.setCornerRadius(r);
        window.setBackgroundDrawable(surface);
        window.setDimAmount(.32f);
        if (panel.routed) dialog.setContentView(panel);
        else {
            ScrollView viewport = new ScrollView(activity);
            viewport.addView(panel, MATCH_PARENT, WRAP_CONTENT);
            dialog.setContentView(viewport);
        }
        dialog.show();
        int width = activity.getResources().getDisplayMetrics().widthPixels;
        window.setLayout(panel.sheet ? MATCH_PARENT : Math.min(dp(560), Math.max(1, width - dp(48))), WRAP_CONTENT);
    }

    private void close(Panel panel) {
        Dialog dialog = panel.dialog;
        if (dialog == null) return;
        dialog.setOnCancelListener(null);
        dialog.dismiss();
        if (panel.getParent() instanceof ViewGroup) ((ViewGroup) panel.getParent()).removeView(panel);
        panel.dialog = null;
    }

    void destroy() {
        for (Panel panel : panels) close(panel);
        wake(activity.getWindow(), false);
    }

    Panel panel(boolean sheet) {
        Panel panel = new Panel(activity, sheet);
        panels.add(panel);
        return panel;
    }

    static final class Panel extends LinearLayout {
        FrameLayout overlay;
        final boolean sheet;
        boolean alert;
        boolean routed;
        Dialog dialog;

        Panel(Context context, boolean sheet) {
            super(context);
            this.sheet = sheet;
            setOrientation(VERTICAL);
        }
    }

    // Only nested scrolls need their own viewport. The Activity wraps the
    // root once, allowing a page's header to stay outside this inner scroll.
    static final class Scroller extends ScrollView {
        final LinearLayout content;

        private Path viewport;

        @Override protected void dispatchDraw(Canvas canvas) {
            float radius = getBackground() instanceof Forma.Surface
                    ? ((Forma.Surface)getBackground()).getCornerRadius() : 0;
            if (radius <= 0) {
                super.dispatchDraw(canvas);
                return;
            }
            if (viewport == null) viewport = new Path();
            viewport.rewind();
            int x = getScrollX(), y = getScrollY();
            viewport.addRoundRect(x, y, x + getWidth(), y + getHeight(), radius, radius, Path.Direction.CW);
            int save = canvas.save();
            canvas.clipPath(viewport);
            super.dispatchDraw(canvas);
            canvas.restoreToCount(save);
        }

        Scroller(Context context) {
            this(context, -1, false, null);
        }

        Scroller(Context context, int node, boolean horizontal, Runnable refresh) {
            super(context);
            content = new LinearLayout(context);
            content.setOrientation(LinearLayout.VERTICAL);
            HorizontalScrollView across = horizontal ? new HorizontalScrollView(context) : null;
            if (across != null) {
                across.setFillViewport(true);
                across.addView(content, WRAP_CONTENT, WRAP_CONTENT);
                addView(across, MATCH_PARENT, WRAP_CONTENT);
            } else addView(content, MATCH_PARENT, WRAP_CONTENT);
            if (refresh == null) return;
            double density = getResources().getDisplayMetrics().density;
            OnScrollChangeListener report = (view, x, y, previousX, previousY) -> {
                Native.clock();
                double left = across == null ? 0 : across.getScrollX() / density;
                if (Native.scroll(node, left, getScrollY() / density) != 0) refresh.run();
            };
            setOnScrollChangeListener(report);
            if (across != null) across.setOnScrollChangeListener(report);
        }
    }

    // A row of controls wraps at the available width. The gap belongs
    // between items and lines, so a new line starts without a leading gap.
    static final class Wrap extends LinearLayout {
        private final int gap, rowGap;
        int columns;

        Wrap(Context context, int gap) {
            this(context, gap, gap);
        }
        Wrap(Context context, int gap, int rowGap) {
            super(context);
            setOrientation(HORIZONTAL);
            this.gap = gap;
            this.rowGap = rowGap;
        }

        private int lines(int width, boolean layout) {
            int limit = Math.max(0, width - getPaddingLeft() - getPaddingRight());
            int x = 0, y = getPaddingTop(), height = 0;
            boolean rtl = getLayoutDirection() == LAYOUT_DIRECTION_RTL;
            for (int i = 0; i < getChildCount(); i++) {
                View child = getChildAt(i);
                if (child.getVisibility() == GONE) continue;
                if (!layout) {
                    ViewGroup.LayoutParams lp = child.getLayoutParams();
                    int w = lp.width >= 0 ? MeasureSpec.makeMeasureSpec(lp.width, MeasureSpec.EXACTLY)
                            : MeasureSpec.makeMeasureSpec(limit, MeasureSpec.AT_MOST);
                    if (columns > 0)
                        w = MeasureSpec.makeMeasureSpec(Math.max(0, (limit + gap) / columns - gap),
                                MeasureSpec.EXACTLY);
                    int h = lp.height >= 0 ? MeasureSpec.makeMeasureSpec(lp.height, MeasureSpec.EXACTLY)
                            : MeasureSpec.makeMeasureSpec(0, MeasureSpec.UNSPECIFIED);
                    child.measure(w, h);
                }
                int w = child.getMeasuredWidth(), h = child.getMeasuredHeight();
                if (x > 0 && x + gap + w > limit) {
                    y += height + rowGap;
                    x = height = 0;
                }
                if (x > 0) x += gap;
                int left = rtl ? width - getPaddingRight() - x - w : getPaddingLeft() + x;
                if (layout) child.layout(left, y, left + w, y + h);
                x += w;
                height = Math.max(height, h);
            }
            return y + height + getPaddingBottom();
        }

        @Override protected void onMeasure(int widthSpec, int heightSpec) {
            int width = MeasureSpec.getSize(widthSpec);
            setMeasuredDimension(width, resolveSize(lines(width, false), heightSpec));
        }

        @Override protected void onLayout(boolean changed, int left, int top, int right, int bottom) {
            lines(right - left, true);
        }
    }
}

package dev.exact.c23;

import android.animation.Animator;
import android.animation.AnimatorListenerAdapter;
import android.animation.ValueAnimator;
import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Rect;
import android.text.TextUtils;
import android.view.View;
import android.view.ViewGroup;
import android.view.ViewTreeObserver;
import android.view.animation.AccelerateInterpolator;
import android.view.animation.DecelerateInterpolator;
import android.widget.Button;
import android.widget.HorizontalScrollView;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.TextView;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.Map;

import static android.view.ViewGroup.LayoutParams.MATCH_PARENT;
import static android.view.ViewGroup.LayoutParams.WRAP_CONTENT;
import static dev.exact.c23.Native.decode;

// Shared Elements uses the same live media and counter views in two places.
// The runtime decides which children exist. A portal with no visible target
// keeps its subtree detached until the target is mounted again.
final class Shared {
    private final Main main;
    private final Forma forma;
    private final View[] views;
    private final int[] owners;
    private final ArrayList<Integer> portals = new ArrayList<>();
    private final HashMap<String, Bitmap> album = new HashMap<>();
    private final HashMap<String, View> names = new HashMap<>();
    private final HashMap<String, Origin> origins = new HashMap<>();
    private final HashMap<View, ValueAnimator> running = new HashMap<>();
    private final ArrayList<View> overlays = new ArrayList<>();
    private int route = -1, visit = -1, revision;
    private String enter;
    private ImageView exit;
    private String leave;

    Shared(Main main, Forma forma, View[] views) {
        this.main = main;
        this.forma = forma;
        this.views = views;
        owners = new int[views.length];
        for (int i = 0; i < views.length; i++) {
            if (forma.has(i, "portal")) {
                owners[i] = i;
                portals.add(i);
            } else if (i > 0) owners[i] = owners[Native.parent(i)];
        }
    }

    final class Photo extends ImageView {
        String path = "", name = "";

        Photo() { super(main); }

        void update(int node) {
            name = forma.prop(node, "sharedElement");
            String src = decode(Native.text(node));
            if (src.equals(path)) return;
            path = src;
            Bitmap image = album.get(src);
            if (image == null) {
                byte[] data = Native.asset(node);
                if (data != null) image = BitmapFactory.decodeByteArray(data, 0, data.length);
                if (image != null) album.put(src, image);
            }
            setImageBitmap(image);
            setScaleType("cover".equals(forma.prop(node, "object-fit")) ? ScaleType.CENTER_CROP : ScaleType.FIT_CENTER);
            setClipToOutline(forma.has(node, "border-radius"));
        }
    }

    static final class Tray extends HorizontalScrollView {
        final LinearLayout content;
        private boolean snap, proximity, dismissOnDrag;
        private int paddingStart, paddingEnd;
        private int[] margins = new int[0];
        private String[] alignments = new String[0];
        private boolean flung;
        Tray(Context context) { this(context, false); }
        Tray(Context context, boolean snap) {
            super(context);
            this.snap = snap;
            setHorizontalScrollBarEnabled(false);
            content = new LinearLayout(context);
            content.setOrientation(LinearLayout.HORIZONTAL);
            addView(content, WRAP_CONTENT, snap ? MATCH_PARENT : WRAP_CONTENT);
        }

        private int px(Forma forma, int node, String key) {
            return Math.round(getResources().getDisplayMetrics().density * Forma.number(forma.prop(node, key)));
        }

        void update(int node, Forma forma) {
            if (!forma.has(node, "scroll-snap-type")) return;
            String mode = forma.prop(node, "scroll-snap-type");
            snap = mode.startsWith("x ");
            proximity = mode.endsWith("proximity");
            dismissOnDrag = forma.has(node, "keyboardDismissMode")
                    && !"none".equals(forma.prop(node, "keyboardDismissMode"));
            paddingStart = px(forma, node, "scroll-padding-left");
            paddingEnd = px(forma, node, "scroll-padding-right");
            if (!(content.getChildAt(0) instanceof LinearLayout)) return;
            int count = ((LinearLayout)content.getChildAt(0)).getChildCount();
            margins = new int[count];
            alignments = new String[count];
            int row = node + 1, j = 0;
            for (int i = row + 1; j < count && i < Native.count() && Native.parent(i) >= row; i++) {
                if (Native.parent(i) != row) continue;
                margins[j] = px(forma, i, "scroll-margin-left");
                alignments[j++] = forma.prop(i, "scroll-snap-align");
            }
        }

        private void settle(int direction) {
            if (!(content.getChildAt(0) instanceof LinearLayout)) return;
            LinearLayout row = (LinearLayout)content.getChildAt(0);
            int end = Math.max(0, content.getWidth() - getWidth());
            int here = getScrollX(), best = direction > 0 ? end : 0;
            for (int j = 0; j < row.getChildCount() && j < margins.length; j++) {
                View item = row.getChildAt(j);
                int start = item.getLeft() - margins[j] - paddingStart;
                int right = item.getRight() - getWidth() + paddingEnd;
                int target = "center".equals(alignments[j]) ? (start + right) / 2
                        : "end".equals(alignments[j]) ? right : start;
                int x = Math.max(0, Math.min(end, target));
                if (direction != 0 && direction * (x - here) <= 0) continue;
                if (Math.abs(x - here) < Math.abs(best - here)) best = x;
            }
            if (!proximity || direction != 0 || Math.abs(best - here) < getWidth() / 3)
                smoothScrollTo(best, 0);
        }

        @Override public void fling(int speed) {
            if (!snap) super.fling(speed);
            else {
                flung = true;
                settle(Integer.signum(speed));
            }
        }

        @Override public boolean onTouchEvent(android.view.MotionEvent event) {
            flung = false;
            boolean handled = super.onTouchEvent(event);
            if (dismissOnDrag && event.getActionMasked() == android.view.MotionEvent.ACTION_MOVE
                    && getWindowInsetsController() != null)
                getWindowInsetsController().hide(android.view.WindowInsets.Type.ime());
            if (snap && !flung && event.getActionMasked() == android.view.MotionEvent.ACTION_UP) settle(0);
            return handled;
        }
    }

    View create(int node) {
        if ("image".equals(decode(Native.tag(node)))) return new Photo();
        if ("tablist".equals(decode(Native.role(node)))) return new Tray(main);
        if (Native.kind(node) != Native.BUTTON || Native.richButton(node) != 0) return null;
        Button button = new Button(main);
        button.setAllCaps(false);
        button.setStateListAnimator(null);
        button.setBackgroundTintList(null);
        button.setMinimumWidth(0);
        button.setMinimumHeight(0);
        button.setMinHeight(0);
        button.setMinWidth(0);
        button.setIncludeFontPadding(false);
        button.setLetterSpacing(0);
        button.setSingleLine();
        button.setTextSize(16);
        button.setOnClickListener(v -> {
            Native.clock();
            if (Native.press(node) != 0) main.refreshRows();
        });
        return button;
    }

    void prepare(int node, View view) {
        if (view instanceof Material.RichButton) {
            Material.RichButton group = (Material.RichButton)view;
            group.setOrientation("row".equals(forma.prop(node, "flex-direction"))
                    ? LinearLayout.HORIZONTAL : LinearLayout.VERTICAL);
        }
        if (view instanceof Orientation.Wrap && node + 1 < views.length) {
            String basis = forma.prop(node + 1, "flex-basis");
            if (basis.endsWith("%")) {
                float fraction = Forma.number(basis.substring(0, basis.length() - 1));
                if (fraction > 0) ((Orientation.Wrap)view).columns = (int)(100 / fraction);
            }
        }
        if (view instanceof TextView && "1".equals(forma.prop(node, "line-clamp"))) {
            TextView text = (TextView)view;
            text.setSingleLine();
            text.setEllipsize(TextUtils.TruncateAt.END);
        }
    }

    boolean shown(int node) {
        return owners[node] == 0 || views[owners[node]].getParent() != null;
    }

    private ViewGroup target(String id) {
        for (int node = 1; node < views.length; node++)
            if (views[node] instanceof LinearLayout && owners[node] == 0 && Native.visible(node) != 0
                    && id.equals(decode(Native.domId(node)))) return (ViewGroup)views[node];
        return null;
    }

    private static final class Origin {
        final View source;
        final int[] position = new int[2];
        final float width, height;
        Origin(View view) {
            source = view;
            source.getLocationInWindow(position);
            width = source.getWidth() * source.getScaleX();
            height = source.getHeight() * source.getScaleY();
        }
    }

    // Rows come and go in response to scroll gestures between C commits.
    private void rows(View view, Map<String, View> items) {
        if (view instanceof Photo) {
            Photo photo = (Photo)view;
            if (!photo.name.isEmpty()) items.put(photo.name, photo);
        } else if (view instanceof ViewGroup) {
            ViewGroup group = (ViewGroup)view;
            for (int i = 0; i < group.getChildCount(); i++) rows(group.getChildAt(i), items);
        }
    }

    private HashMap<String, View> elements() {
        HashMap<String, View> current = new HashMap<>(names);
        for (View view : views)
            if (view instanceof Lists && view.isShown()) rows(((Lists)view).rows, current);
        return current;
    }

    void begin() {
        origins.clear();
        for (Map.Entry<String, View> entry : elements().entrySet()) {
            View source = entry.getValue();
            if (source.isShown() && source.getWidth() > 0 && source.getHeight() > 0)
                origins.put(entry.getKey(), new Origin(source));
        }
        names.clear();
        int next = (int)Forma.number(decode(Native.navKey(0)));
        if (visit != next) {
            int destination = -1;
            for (int i = 1; i < views.length; i++) {
                if (Native.parent(i) == 0 && Native.visible(i) != 0 && Native.absolute(i) != 0
                        && decode(Native.navKey(i)).equals(Integer.toString(next))) destination = i;
            }
            if (route >= 0 && destination >= 0 && ValueAnimator.areAnimatorsEnabled()) {
                if (next > visit) enter = forma.prop(destination, "view-transition-new");
                else {
                    leave = forma.prop(route, "view-transition-old");
                    if (!"none".equals(leave)) exit = snapshot(views[route]);
                }
            }
            route = destination;
            visit = next;
        }
        for (int node : portals) {
            View child = views[node];
            ViewGroup old = (ViewGroup)child.getParent();
            ViewGroup host = Native.visible(node) == 0 ? null : target(forma.prop(node, "portal"));
            if (old == host) continue;
            if (old != null) old.removeView(child);
            if (host != null) host.addView(child, MATCH_PARENT, MATCH_PARENT);
        }
    }

    void update(int node, View view) {
        if (view instanceof Photo) ((Photo)view).update(node);
        if (view instanceof Player) view.setClipToOutline(forma.has(node, "border-radius"));
        if (view instanceof Button && "tab".equals(decode(Native.role(node))))
            view.setSelected(Native.selected(node) != 0);
        String name = forma.prop(node, "sharedElement");
        if (!name.isEmpty()) names.put(name, view);
    }

    // Only an outgoing page uses a snapshot. Arriving elements animate
    // in the live view hierarchy, including a playing video in a portal.
    private ImageView snapshot(View page) {
        int w = page.getWidth(), h = page.getHeight();
        if (w <= 0 || h <= 0) return null;
        float scale = Math.min(1, 1440f / Math.max(w, h));
        Bitmap pixels = Bitmap.createBitmap(Math.max(1, Math.round(w * scale)),
                Math.max(1, Math.round(h * scale)), Bitmap.Config.ARGB_8888);
        Canvas canvas = new Canvas(pixels);
        canvas.scale(scale, scale);
        page.draw(canvas);
        ImageView image = new ImageView(main);
        image.setScaleType(ImageView.ScaleType.FIT_XY);
        image.setImageBitmap(pixels);
        image.layout(page.getLeft(), page.getTop(), page.getRight(), page.getBottom());
        return image;
    }

    private void page(View target, String rule, boolean entering) {
        if ("none".equals(rule)) return;
        int ms = 220;
        float fraction = .08f;
        if (!rule.isEmpty()) {
            String[] parts = rule.split(" ");
            if (parts.length > 1 && parts[1].endsWith("ms"))
                ms = (int)Forma.number(parts[1].substring(0, parts[1].length() - 2));
            fraction = rule.startsWith("fade-") ? 0 : .1f;
        }
        if (entering) {
            target.animate().cancel();
            target.setAlpha(0);
            target.setTranslationX(fraction * target.getWidth());
            target.animate().alpha(1).translationX(0).setDuration(ms)
                    .setInterpolator(new DecelerateInterpolator()).start();
        } else {
            ViewGroup root = (ViewGroup)views[0];
            root.getOverlay().add(target);
            overlays.add(target);
            target.animate().alpha(0).translationX(fraction * target.getWidth()).setDuration(ms)
                    .setInterpolator(new AccelerateInterpolator()).withEndAction(() -> {
                        root.getOverlay().remove(target);
                        overlays.remove(target);
                    }).start();
        }
    }

    private void fly(Origin origin, View target) {
        if (origin.source == target || target.getWidth() == 0 || target.getHeight() == 0) return;
        ValueAnimator previous = running.get(target);
        if (previous != null) previous.cancel();
        target.requestRectangleOnScreen(new Rect(0, 0, target.getWidth(), target.getHeight()), true);
        int[] at = new int[2];
        target.getLocationInWindow(at);
        int dx = origin.position[0] - at[0], dy = origin.position[1] - at[1];
        float sx = origin.width / target.getWidth(), sy = origin.height / target.getHeight();
        if (dx == 0 && dy == 0 && sx == 1 && sy == 1) return;
        // A card can travel across columns and beyond the bounds of its row.
        ArrayList<ViewGroup> clips = new ArrayList<>();
        View ancestor = target;
        while (ancestor.getParent() instanceof ViewGroup && ancestor != views[0]) {
            ViewGroup box = (ViewGroup)ancestor.getParent();
            if (box.getClipChildren()) {
                box.setClipChildren(false);
                clips.add(box);
            }
            ancestor = box;
        }
        target.setPivotX(0);
        target.setPivotY(0);
        target.setTranslationZ(1);
        ValueAnimator animation = ValueAnimator.ofFloat(1, 0).setDuration(540);
        // Analytic solution of the example's damped spring (k=240, c=26, m=1).
        animation.setInterpolator(progress -> {
            if (progress >= 1) return 1;
            double seconds = .54 * progress, w = Math.sqrt(71);
            return (float)(1 - Math.exp(-13 * seconds)
                    * (Math.cos(w * seconds) + 13 / w * Math.sin(w * seconds)));
        });
        animation.addUpdateListener(a -> {
            float remaining = (float)a.getAnimatedValue();
            target.setTranslationX(dx * remaining);
            target.setTranslationY(dy * remaining);
            target.setScaleX(1 + (sx - 1) * remaining);
            target.setScaleY(1 + (sy - 1) * remaining);
        });
        animation.addListener(new AnimatorListenerAdapter() {
            @Override public void onAnimationEnd(Animator finished) {
                target.setTranslationZ(0);
                target.setTranslationX(0);
                target.setTranslationY(0);
                target.setScaleX(1);
                target.setScaleY(1);
                for (ViewGroup box : clips) box.setClipChildren(true);
                running.remove(target);
            }
        });
        running.put(target, animation);
        animation.start();
    }

    void finish() {
        if (enter == null && exit == null && origins.isEmpty()) return;
        int epoch = ++revision;
        views[0].getViewTreeObserver().addOnPreDrawListener(new ViewTreeObserver.OnPreDrawListener() {
            @Override public boolean onPreDraw() {
                views[0].getViewTreeObserver().removeOnPreDrawListener(this);
                if (epoch != revision) return true;
                if (route >= 0 && enter != null) page(views[route], enter, true);
                if (exit != null) page(exit, leave, false);
                enter = null;
                exit = null;
                if (ValueAnimator.areAnimatorsEnabled())
                    for (Map.Entry<String, View> item : elements().entrySet()) {
                        Origin origin = origins.get(item.getKey());
                        if (origin != null) fly(origin, item.getValue());
                    }
                return true;
            }
        });
        views[0].invalidate();
    }

    void destroy() {
        revision++;
        for (ValueAnimator animation : new ArrayList<>(running.values())) animation.cancel();
        for (View page : overlays) {
            page.animate().cancel();
            ((ViewGroup)views[0]).getOverlay().remove(page);
        }
        overlays.clear();
    }
}

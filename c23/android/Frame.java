package dev.exact.c23;

import android.Manifest;
import android.app.Activity;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Matrix;
import android.graphics.Outline;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.provider.Settings;
import android.view.MotionEvent;
import android.view.TextureView;
import android.view.View;
import android.view.ViewOutlineProvider;
import android.widget.FrameLayout;
import android.widget.LinearLayout;

import java.util.Locale;
import java.util.function.Consumer;
import java.util.function.Function;
import org.json.JSONException;
import org.json.JSONObject;
import static java.nio.charset.StandardCharsets.UTF_8;

/** Frame's preview, in-memory shutter and color sampler. Commands and the
 * four visible host phases follow apps/frame/modules/camera/android. */
final class Frame extends FrameLayout {
    static final int REQUEST = 4062;
    interface Camera {
        void start(Consumer<Boolean> opened);
        void focus(float x, float y);
        Bitmap frame();
        void close();
    }
    Function<TextureView, Camera> provider = FrameCamera::new;
    Consumer<String> copy;
    Runnable settings;
    private final Activity activity;
    private final Runnable refresh;
    private final TextureView preview;
    private final float dp;
    private final Paint ink = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Runnable tick = this::countdown;
    private final Runnable hideMarker = () -> { marker = false; invalidate(); };
    private int node = -1, waiting = -1, asked;
    private String feed = "", target, phase = "";
    private boolean resumed, obscured = true, marker;
    boolean grid;
    int seconds;
    private float markerX, markerY;
    private Bitmap sample, still;
    private Camera camera;

    Frame(Activity activity, Runnable refresh, Bundle saved) {
        super(activity);
        this.activity = activity;
        this.refresh = refresh;
        if (Build.VERSION.SDK_INT >= 33) activity.setRecentsScreenshotEnabled(false);
        if (saved != null) {
            waiting = saved.getInt("frame.slot", -1);
            asked = saved.getInt("frame.token", 0);
        }
        copy = text -> activity.getSystemService(ClipboardManager.class)
                .setPrimaryClip(ClipData.newPlainText("", text));
        settings = () -> activity.startActivity(new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS,
                Uri.parse("package:" + activity.getPackageName())));
        dp = getResources().getDisplayMetrics().density;
        setClipToOutline(true);
        setOutlineProvider(new ViewOutlineProvider() {
            @Override public void getOutline(View v, Outline outline) {
                outline.setRoundRect(0, 0, getWidth(), getHeight(), 26 * dp);
            }
        });
        setBackgroundColor(Color.BLACK);
        setFocusable(true);
        preview = new TextureView(activity);
        preview.setVisibility(INVISIBLE);
        addView(preview, -1, -1);
    }

    private boolean granted() {
        return activity.checkSelfPermission(Manifest.permission.CAMERA) == PackageManager.PERMISSION_GRANTED;
    }

    void prepare(int node, View view, Forma forma) {
        if (view instanceof Material.CanvasLabel && forma.has(node, "min-width")) {
            int width = Math.round(Forma.number(forma.prop(node, "min-width")) * dp);
            if (width > 0) ((Material.CanvasLabel)view).setMinWidth(width);
        }
        if (view instanceof LinearLayout && "center".equals(forma.prop(node, "align-items")))
            view.addOnLayoutChangeListener((v, l, t, r, b, ol, ot, or, ob) -> centerRow((LinearLayout)v));
    }

    // Keep weighted widths fractional when the two pills share the available
    // width. LinearLayout has already allocated integer hit targets.
    private static void flex(LinearLayout row) {
        int space = row.getWidth() - row.getPaddingLeft() - row.getPaddingRight();
        float total = 0;
        for (int i = 0; i < row.getChildCount(); i++) {
            View child = row.getChildAt(i);
            if (child.getVisibility() == GONE) continue;
            LinearLayout.LayoutParams lp = (LinearLayout.LayoutParams)child.getLayoutParams();
            if (!(child instanceof Material.RichButton) || !(child.getBackground() instanceof Forma.Surface)
                    || lp.weight <= 0 || lp.width != 0) return;
            space -= lp.leftMargin + lp.rightMargin;
            total += lp.weight;
        }
        if (total <= 0 || space <= 0) return;
        row.setClipChildren(false);
        float left = row.getPaddingLeft();
        for (int i = 0; i < row.getChildCount(); i++) {
            if (row.getChildAt(i).getVisibility() == GONE) continue;
            LinearLayout button = (LinearLayout)row.getChildAt(i);
            LinearLayout.LayoutParams lp = (LinearLayout.LayoutParams)button.getLayoutParams();
            float width = space * lp.weight / total;
            left += lp.leftMargin;
            button.setX(left);
            Forma.Surface fill = (Forma.Surface)button.getBackground();
            fill.canvasBox(0, 0, false);
            fill.flexWidth = width;
            float shift = (width - button.getWidth()) / 2;
            for (int j = 0; j < button.getChildCount(); j++) {
                View child = button.getChildAt(j);
                if (button.getChildCount() == 1) child.setX((width - child.getWidth()) / 2);
                else child.setTranslationX(shift);
            }
            left += width + lp.rightMargin;
        }
    }

    // LinearLayout rounds down the half pixel when row and child heights
    // differ in parity. The Android canvas retains that fraction at paint time.
    private static void centerRow(LinearLayout row) {
        boolean horizontal = row.getOrientation() == LinearLayout.HORIZONTAL;
        int top = row.getPaddingTop();
        int span = row.getHeight() - top - row.getPaddingBottom();
        int left = row.getPaddingLeft();
        int width = row.getWidth() - left - row.getPaddingRight();
        float offset = 0;
        if (!horizontal && row.getChildCount() != 0) {
            View first = row.getChildAt(0), last = row.getChildAt(row.getChildCount() - 1);
            offset = top + (span - (last.getBottom() - first.getTop())) / 2f - first.getTop();
        }
        for (int i = 0; i < row.getChildCount(); i++) {
            View child = row.getChildAt(i);
            if (child.getVisibility() == GONE) continue;
            if (horizontal) child.setY(top + (span - child.getHeight()) / 2f);
            else child.setTranslationY(offset);
            if (!horizontal || row.getChildCount() == 1) child.setX(left + (width - child.getWidth()) / 2f);
        }
        if (horizontal) flex(row);
    }

    void save(Bundle bundle) {
        bundle.putInt("frame.slot", waiting);
        bundle.putInt("frame.token", asked);
    }

    void answered() {
        int slot = waiting;
        waiting = -1;
        if (slot < 0) return;
        String result = granted() ? "\"live\"" : "\"denied\"";
        if (Native.serviceReply(slot, asked, result.getBytes(UTF_8)) != 0) refresh.run();
    }

    void sync() {
        if (!resumed) return;
        for (int i = 0; i < Native.serviceCount(); i++) {
            int token = Native.serviceToken(i);
            if (token <= 0 || (waiting == i && asked == token)
                    || !"enable".equals(Native.decode(Native.serviceName(i)))) continue;
            waiting = i;
            asked = token;
            if (granted()) answered();
            else {
                try {
                    activity.requestPermissions(new String[]{Manifest.permission.CAMERA}, REQUEST);
                } catch (RuntimeException e) { answered(); }
            }
        }
    }

    void update(int i, Forma style) {
        node = i;
        target = Native.decode(Native.domId(i));
        grid = "true".equals(style.prop(i, "grid"));
        String next = style.prop(i, "feed");
        if (!feed.equals(next)) {
            feed = next;
            post(() -> { if (feed.equals(next)) resumePreview(); });
        }
        setContentDescription("live".equals(phase) ? "Camera preview. Tap to focus"
                : "review".equals(phase) ? "Photo. Tap to pick a color"
                : "busy".equals(phase) ? "Capturing" : "Sample landscape");
        setClickable("live".equals(phase) || "review".equals(phase));
        invalidate();
    }

    private void event(int kind, String text) {
        Native.clock();
        if (Native.event(node, kind, text.getBytes(UTF_8)) != 0) refresh.run();
    }

    private void show(String next) {
        if (phase.equals(next)) return;
        phase = next;
        event(65536, phase);
    }

    void active(boolean active) {
        resumed = active;
        if (active) resumePreview();
        else stop();
    }

    @Override public void onVisibilityAggregated(boolean visible) {
        super.onVisibilityAggregated(visible);
        if (visible) resumePreview();
        else if (preview != null) stop();
    }

    private void resumePreview() {
        if (!resumed || !isShown() || feed.isEmpty()) return;
        if ("review".equals(phase)) {
            obscured = false;
            invalidate();
            return;
        }
        if (camera != null && !"sample".equals(feed) && granted()) return;
        stop();
        obscured = false;
        if ("sample".equals(feed)) show("sample");
        else if (granted()) {
            show("busy");
            preview.setVisibility(VISIBLE);
            Camera capture = provider.apply(preview);
            camera = capture;
            capture.start(ok -> {
                if (capture != camera) return;
                if (!ok) stop();
                obscured = false;
                show(ok ? "live" : "error");
            });
        } else if ("denied".equals(feed) || activity.shouldShowRequestPermissionRationale(Manifest.permission.CAMERA))
            show("denied");
        else show("ask");
    }

    private void stop() {
        removeCallbacks(tick);
        removeCallbacks(hideMarker);
        seconds = 0;
        marker = false;
        obscured = true;
        Camera old = camera;
        camera = null;
        if (old != null) old.close();
        preview.setVisibility(INVISIBLE);
        invalidate();
    }

    boolean effect(String kind, JSONObject args) throws JSONException {
        if ("copyText".equals(kind)) {
            copy.accept(args.getString("text"));
            return true;
        }
        if (!resumed || !isShown() || !args.optString("target").equals(target)) return false;
        switch (kind) {
            case "settings":
                settings.run();
                break;
            case "retake":
                if ("review".equals(phase) || "error".equals(phase)) {
                    still = null;
                    phase = "";
                    resumePreview();
                }
                break;
            case "shutter":
                if ("sample".equals(phase) || "live".equals(phase)) {
                    seconds = args.optBoolean("delay") ? 3 : 0;
                    show("busy");
                    shutterStep();
                }
                break;
            default: return false;
        }
        return true;
    }

    private void countdown() {
        if (seconds > 0) seconds--;
        shutterStep();
    }

    private void shutterStep() {
        if (!resumed || !"busy".equals(phase) || !isShown()) return;
        invalidate();
        if (seconds > 0) {
            postDelayed(tick, 1000);
            return;
        }
        Bitmap frame = freeze();
        stop();
        obscured = false;
        still = frame;
        show(still != null ? "review" : "error");
        if (still != null) pick(getWidth() / 2f, getHeight() / 2f);
    }

    private Bitmap landscape() {
        if (sample == null) sample = new Landscape().draw();
        return sample;
    }

    private float scale(Bitmap image) {
        return Math.max(getWidth() / (float)image.getWidth(), getHeight() / (float)image.getHeight());
    }

    private void centered(Canvas c, Bitmap image) {
        float k = scale(image);
        c.save();
        c.translate((getWidth() - image.getWidth() * k) / 2, (getHeight() - image.getHeight() * k) / 2);
        c.scale(k, k);
        c.drawBitmap(image, 0, 0, ink);
        c.restore();
    }

    private Bitmap freeze() {
        if (getWidth() <= 0 || getHeight() <= 0) return null;
        Bitmap frame = Bitmap.createBitmap(getWidth(), getHeight(), Bitmap.Config.ARGB_8888);
        Canvas c = new Canvas(frame);
        ink.setColor(Color.WHITE);
        if (camera == null) centered(c, landscape());
        else {
            Bitmap pixels = camera.frame();
            if (pixels == null) return null;
            c.drawBitmap(pixels, preview.getTransform(new Matrix()), ink);
        }
        return frame;
    }

    private void pick(float x, float y) {
        float k = scale(still);
        int w = still.getWidth(), h = still.getHeight();
        int u = Math.min(w - 1, Math.max(0, (int)((x - getWidth() / 2f) / k + w / 2f)));
        int v = Math.min(h - 1, Math.max(0, (int)((y - getHeight() / 2f) / k + h / 2f)));
        int r = 0, g = 0, b = 0, n = 0;
        for (int row = Math.max(0, v - 2); row <= Math.min(h - 1, v + 2); row++) {
            for (int col = Math.max(0, u - 2); col <= Math.min(w - 1, u + 2); col++) {
                int pixel = still.getPixel(col, row);
                r += Color.red(pixel);
                g += Color.green(pixel);
                b += Color.blue(pixel);
                n++;
            }
        }
        mark(x, y, false);
        event(131072, String.format(Locale.ROOT, "#%02X%02X%02X", (r+n/2)/n, (g+n/2)/n, (b+n/2)/n));
    }

    private void mark(float x, float y, boolean transientMark) {
        removeCallbacks(hideMarker);
        marker = true;
        markerX = x;
        markerY = y;
        if (transientMark) postDelayed(hideMarker, 900);
        invalidate();
    }

    private void tap(float x, float y) {
        if ("live".equals(phase) && camera != null) {
            camera.focus(x, y);
            mark(x, y, true);
        } else if ("review".equals(phase) && still != null) pick(x, y);
    }

    @Override public boolean onTouchEvent(MotionEvent e) {
        if (!isClickable()) return false;
        if (e.getActionMasked() == MotionEvent.ACTION_UP) tap(e.getX(), e.getY());
        return true;
    }

    @Override public boolean performClick() {
        super.performClick();
        tap(getWidth() / 2f, getHeight() / 2f);
        return true;
    }

    @Override protected void dispatchDraw(Canvas c) {
        if (obscured) return;
        ink.setColor(Color.WHITE);
        ink.setStyle(Paint.Style.FILL);
        if ("review".equals(phase) && still != null) centered(c, still);
        else if (camera != null) super.dispatchDraw(c);
        else centered(c, landscape());
        if (grid && !"review".equals(phase)) {
            ink.setColor(0xa6ffffff);
            ink.setStrokeWidth(1);
            for (int i = 1; i <= 2; i++) {
                float x = getWidth() * i / 3f, y = getHeight() * i / 3f;
                c.drawLine(x, 0, x, getHeight(), ink);
                c.drawLine(0, y, getWidth(), y, ink);
            }
        }
        if (seconds > 0) {
            ink.setColor(Color.WHITE);
            ink.setTypeface(Typeface.DEFAULT_BOLD);
            ink.setTextSize(96 * dp);
            ink.setTextAlign(Paint.Align.CENTER);
            ink.setShadowLayer(3 * dp, 0, dp, 0x77000000);
            c.drawText(String.valueOf(seconds), getWidth() / 2f, (getHeight() - ink.ascent() - ink.descent()) / 2f, ink);
            ink.clearShadowLayer();
        }
        if (marker) {
            ink.setStyle(Paint.Style.STROKE);
            ink.setStrokeWidth(3 * dp);
            ink.setColor(0x88000000);
            c.drawCircle(markerX, markerY + dp, 17 * dp, ink);
            ink.setColor(Color.WHITE);
            c.drawCircle(markerX, markerY, 17 * dp, ink);
        }
    }

    static final class Tools extends LinearLayout {
        Tools(Context context) {
            super(context);
            setOrientation(HORIZONTAL);
            setClipChildren(false);
        }
        @Override protected void onLayout(boolean changed, int l, int t, int r, int b) {
            super.onLayout(changed, l, t, r, b);
            int free = getWidth(), visible = 0;
            for (int i = 0; i < getChildCount(); i++) {
                View child = getChildAt(i);
                if (child.getVisibility() == GONE) continue;
                free -= child.getMeasuredWidth();
                visible++;
            }
            if (visible == 0 || free <= 0) return;
            float gap = free / (float)visible;
            float x = gap / 2;
            float unit = getResources().getDisplayMetrics().density / 64f;
            for (int i = 0; i < getChildCount(); i++) {
                View child = getChildAt(i);
                if (child.getVisibility() == GONE) continue;
                // Keep the actual child bounds at the target. Only the fraction
                // from the scene's 1/64 dp layout needs a draw translation.
                child.offsetLeftAndRight(Math.round(x) - child.getLeft());
                child.setX((float)Math.floor(x / unit) * unit);
                x += child.getWidth() + gap;
            }
        }
    }
}

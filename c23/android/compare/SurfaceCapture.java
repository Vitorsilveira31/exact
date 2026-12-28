package capture;

import android.content.res.Configuration;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.os.SystemClock;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.EditText;
import java.io.File;
import java.io.FileOutputStream;
import java.nio.file.Files;
import java.time.Duration;
import java.util.concurrent.TimeUnit;
import org.robolectric.shadows.ShadowChoreographer;
import org.robolectric.shadows.ShadowLooper;

public final class SurfaceCapture {
    public static final int WIDTH = 402;
    public static final int HEIGHT = 920;
    public static final String QUALIFIERS = "w402dp-h920dp-notnight-mdpi";
    public static final String REPLY = "[{\"id\":31,\"title\":\"Canvas bag\"},{\"id\":45,\"title\":\"Flask\"}]";
    public static final String BOARD = "{\"design\":\"original\",\"bounds\":{\"live\":1,\"refreshes\":2},\"cards\":["
            + "{\"name\":\"notes\",\"host\":\"web\",\"live\":false,\"current\":true,\"refreshing\":false}]}";
    public static final String ACCEPTED = "{\"accepted\":true}";
    public static final String LOCKED = "{\"accepted\":false,\"refused\":"
            + "{\"code\":\"readonly\",\"message\":\"Locked\",\"fix\":\"Choose another token\"}}";
    public static final String APP = System.getProperty("contract");
    public static final File OUT = new File(System.getProperty("outdir"));

    public static void layout(View view) {
        Configuration config = view.getResources().getConfiguration();
        if (view.getResources().getDisplayMetrics().density != 1.0f || config.fontScale != 1.0f ||
                (config.uiMode & Configuration.UI_MODE_NIGHT_MASK) != Configuration.UI_MODE_NIGHT_NO)
            throw new AssertionError("Unexpected metrics: " + config);
        for (int pass = 0; pass < 2; ++pass) {
            view.measure(View.MeasureSpec.makeMeasureSpec(WIDTH, View.MeasureSpec.EXACTLY),
                         View.MeasureSpec.makeMeasureSpec(HEIGHT, View.MeasureSpec.EXACTLY));
            view.layout(0, 0, WIDTH, HEIGHT);
        }
        if (view.getWidth() != WIDTH || view.getHeight() != HEIGHT)
            throw new AssertionError("Unexpected viewport");
    }

    public static void prepareGestures() {
        // Both hosts use the same simulated vsync for spring animations.
        ShadowChoreographer.setPaused(true);
        ShadowChoreographer.setFrameDelay(Duration.ofMillis(16));
    }

    public static void settleGestures() {
        for (int i = 0; i < 80; i++) ShadowLooper.idleMainLooper(16, TimeUnit.MILLISECONDS);
    }

    public static void swipeFirstRow(View target) {
        // Drag horizontally across the first row, from (270, 194) to (95, 194).
        // The next row moves into the same position once the deletion settles.
        swipe(target, 270, 194, -175);
    }

    public static void swipe(View target, int x, int y, int dx) {
        drag(target, x, y, dx, 0, 0);
    }

    public interface Checkpoint {
        void capture(String phase, String label) throws Exception;
    }

    public static void reorder(View target, Checkpoint check) throws Exception {
        // Move t1 before t4. Transfer c1 to an empty list, then back before c2.
        drag(target, 43, 158, 0, 110, 0);
        check.capture("moved", "Drops: 1 · t1->t4");
        drag(target, 47, 430, 235, 0, 0);
        check.capture("transferred", "Drops: 2 · c1:col-todo->col-done@end");
        drag(target, 237, 430, -190, -6, 0);
        check.capture("returned", "Drops: 3 · c1:col-done->col-todo@c2");
    }

    public static void gesturesAfterRemount(View target, Checkpoint check) throws Exception {
        // The contract rejects the first small photo offset and keeps the second.
        swipe(target, 100, 214, 46);
        check.capture("photo-rest", "Photo commits: 1");
        swipe(target, 100, 214, 128);
        check.capture("photo", "Photo commits: 2");
        swipe(target, 220, 214, 0);
        swipe(target, 220, 214, 0);
        check.capture("double-tap", "Photo commits: 2");
        drag(target, 80, 280, 130, 0, 400);
        check.capture("hold-drop", "Holds: 1 · Drops: 1");
        drag(target, 80, 346, 0, -90, 0);
        check.capture("height-up", "Drawer: 124px");
        drag(target, 80, 346, 0, 90, 0);
        check.capture("height-down", "Drawer: 64px");
        drag(target, 80, 490, 0, -260, 0);
        check.capture("sheet", "Detent: -220px");
    }

    private static void drag(View target, int x, int y, int dx, int dy, int holdMs) {
        long time = SystemClock.uptimeMillis();
        for (int n = 0; n <= 6; ++n) {
            int action = n == 0 ? MotionEvent.ACTION_DOWN : n == 6 ? MotionEvent.ACTION_UP : MotionEvent.ACTION_MOVE;
            MotionEvent event = MotionEvent.obtain(time, SystemClock.uptimeMillis(), action,
                    x + dx * Math.min(n, 5) / 5f, y + dy * Math.min(n, 5) / 5f, 0);
            try {
                if (!target.dispatchTouchEvent(event)) throw new AssertionError("Missed gesture at step " + n);
            } finally {
                event.recycle();
            }
            ShadowLooper.idleMainLooper(n == 0 && holdMs > 0 ? holdMs : 16, TimeUnit.MILLISECONDS);
        }
    }

    // A screenshot cannot tell which keyboard, return key or autofill
    // service Android will offer. Read the mounted controls in view order.
    private static void fieldTraits(View view, StringBuilder out) {
        if (view.getVisibility() != View.VISIBLE) return;
        if (view instanceof EditText) {
            EditText field = (EditText)view;
            String[] hints = field.getAutofillHints();
            out.append(field.getInputType()).append('\t').append(field.getImeOptions())
                .append('\t').append(field.getShowSoftInputOnFocus())
                .append('\t').append(field.getImportantForAutofill())
                .append('\t').append(hints == null ? "" : String.join(",", hints)).append('\n');
        }
        if (view instanceof ViewGroup) {
            ViewGroup group = (ViewGroup)view;
            for (int i = 0; i < group.getChildCount(); i++) fieldTraits(group.getChildAt(i), out);
        }
    }

    public static void draw(View view, String phase, String data) throws Exception {
        draw(view, phase, data, null);
    }

    public static void draw(View view, String phase, String data, Runnable afterDraw) throws Exception {
        draw(view, phase, data, afterDraw, OUT);
    }

    public static void draw(View view, String phase, String data, Runnable afterDraw, File out) throws Exception {
        layout(view);
        Bitmap img = Bitmap.createBitmap(WIDTH, HEIGHT, Bitmap.Config.ARGB_8888);
        Canvas canvas = new Canvas(img);
        if ("product-tabs".equals(APP)) {
            // Initializing the first draw can advance Robolectric's clock.
            // Prime both hosts before sampling and clear the whole surface.
            if ("initial".equals(phase)) {
                view.draw(canvas);
                img.eraseColor(0);
            }
            // Match the original ring's 1.2 s clock. Sample a second angle
            // after upload without changing the system animation settings.
            long t = "uploaded".equals(phase) ? 300 : 0;
            long delay = Math.floorMod(t - SystemClock.uptimeMillis(), 1200L);
            org.robolectric.shadows.ShadowSystemClock.advanceBy(Duration.ofMillis(delay));
            view.draw(canvas);
            if (SystemClock.uptimeMillis() % 1200 != t) throw new AssertionError("Progress clock");
        } else view.draw(canvas);
        StringBuilder fields = new StringBuilder();
        fieldTraits(view, fields);
        if (afterDraw != null) afterDraw.run();
        if (!out.isDirectory() && !out.mkdirs()) throw new AssertionError("Cannot open "+out);
        try (FileOutputStream sink = new FileOutputStream(new File(out, phase + ".png"))) {
            if (!img.compress(Bitmap.CompressFormat.PNG, 100, sink)) throw new AssertionError("PNG");
        }
        Files.writeString(new File(out, phase + ".tsv").toPath(), data);
        Files.writeString(new File(out, phase + ".fields").toPath(), fields);
        img.recycle();
        System.out.println(APP + " / " + phase + " rendered");
    }
}

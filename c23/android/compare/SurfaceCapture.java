package capture;

import android.content.res.Configuration;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.os.SystemClock;
import android.view.MotionEvent;
import android.view.View;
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
        long time = SystemClock.uptimeMillis();
        for (int n = 0; n <= 6; ++n) {
            int action = n == 0 ? MotionEvent.ACTION_DOWN : n == 6 ? MotionEvent.ACTION_UP : MotionEvent.ACTION_MOVE;
            MotionEvent event = MotionEvent.obtain(time, SystemClock.uptimeMillis(), action,
                    x + dx * Math.min(n, 5) / 5f, y, 0);
            try {
                if (!target.dispatchTouchEvent(event)) throw new AssertionError("Missed gesture at step " + n);
            } finally {
                event.recycle();
            }
            ShadowLooper.idleMainLooper(16, TimeUnit.MILLISECONDS);
        }
    }

    public static void draw(View view, String phase, String data) throws Exception {
        layout(view);
        Bitmap img = Bitmap.createBitmap(WIDTH, HEIGHT, Bitmap.Config.ARGB_8888);
        view.draw(new Canvas(img));
        if (!OUT.isDirectory() && !OUT.mkdirs()) throw new AssertionError("Cannot open "+OUT);
        try (FileOutputStream sink = new FileOutputStream(new File(OUT, phase + ".png"))) {
            if (!img.compress(Bitmap.CompressFormat.PNG, 100, sink)) throw new AssertionError("PNG");
        }
        Files.writeString(new File(OUT, phase + ".tsv").toPath(), data);
        img.recycle();
        System.out.println(APP + " / " + phase + " rendered");
    }
}

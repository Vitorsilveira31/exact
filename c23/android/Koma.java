package dev.exact.c23;

import android.app.Activity;
import android.graphics.Bitmap;
import android.graphics.Rect;
import android.os.Handler;
import android.os.Looper;
import android.view.KeyEvent;
import android.view.PixelCopy;
import android.view.View;
import android.view.Window;
import java.util.function.Consumer;
import org.json.JSONObject;
import static java.nio.charset.StandardCharsets.UTF_8;

final class Koma {
    interface Copy {
        void request(Window source, Rect bounds, Consumer<Boolean> result);
    }

    private final Activity activity;
    private final Runnable refresh;
    private View button;
    private int pending;
    private boolean armed, destroyed;
    Copy copy = Koma::window;

    Koma(Activity activity, Runnable refresh) {
        this.activity = activity;
        this.refresh = refresh;
        activity.setTitle("Koma");
    }

    void attach(int node, View view, Forma style) {
        if (!"Control+Shift+PrintScreen".equals(style.prop(node, "aria-keyshortcuts"))) return;
        button = view;
        view.setOnClickListener(v -> {
            if (!v.isEnabled() || !activity.hasWindowFocus() || pending != 0) return;
            Native.clock();
            if (Native.press(node) != 0) {
                armed = true;
                refresh.run();
            }
        });
    }

    boolean shortcut(KeyEvent event) {
        if (event.getKeyCode() != KeyEvent.KEYCODE_SYSRQ || !activity.hasWindowFocus()
                || !event.isCtrlPressed() || !event.isShiftPressed() || event.isAltPressed()
                || event.isMetaPressed() || button == null || !button.isShown()) return false;
        if (event.getAction() == KeyEvent.ACTION_DOWN && event.getRepeatCount() == 0 && button.isEnabled())
            button.performClick();
        return true;
    }

    void sync() {
        if (pending != 0 || destroyed) return;
        for (int i = 0; i < Native.serviceCount(); i++) {
            int token = Native.serviceToken(i);
            if (token <= 0 || !"captureScreens".equals(Native.decode(Native.serviceName(i)))) continue;
            pending = token;
            int slot = i;
            View content = activity.findViewById(android.R.id.content);
            if (!armed || !activity.hasWindowFocus() || content == null || !content.isShown()
                    || content.getWidth() <= 0 || content.getHeight() <= 0) {
                // Never start a new capture on restoration of an old request.
                finish(slot, token, null);
                return;
            }
            armed = false;
            int[] xy = new int[2];
            content.getLocationInWindow(xy);
            Rect rect = new Rect(xy[0], xy[1], xy[0] + content.getWidth(), xy[1] + content.getHeight());
            int dpi = content.getResources().getDisplayMetrics().densityDpi;
            String summary = "App window: " + rect.width() + " × " + rect.height() + " px, " + dpi + " DPI.";
            copy.request(activity.getWindow(), rect, ok -> finish(slot, token, ok ? summary : null));
            return;
        }
    }

    private void finish(int slot, int token, String summary) {
        if (pending != token || destroyed) return;
        pending = 0;
        byte[] result = summary == null ? null : JSONObject.quote(summary).getBytes(UTF_8);
        if (Native.serviceReply(slot, token, result) != 0) refresh.run();
    }

    private static void window(Window window, Rect rect, Consumer<Boolean> result) {
        // PixelCopy is restricted to the requesting Activity's own content.
        // The transient bitmap is released before reporting the dimensions.
        if ((long)rect.width() * rect.height() > 8_388_608) {
            result.accept(false);
            return;
        }
        Bitmap bitmap = Bitmap.createBitmap(rect.width(), rect.height(), Bitmap.Config.ARGB_8888);
        try {
            PixelCopy.request(window, rect, bitmap, status -> {
                bitmap.recycle();
                result.accept(status == PixelCopy.SUCCESS);
            }, new Handler(Looper.getMainLooper()));
        } catch (RuntimeException unavailable) {
            bitmap.recycle();
            result.accept(false);
        }
    }

    void destroy() { destroyed = true; }
}

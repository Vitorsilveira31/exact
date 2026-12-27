package dev.exact.c23;

import android.app.Activity;
import android.content.Intent;
import android.view.KeyEvent;
import android.view.View;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.util.Locale;
import org.json.JSONObject;
import static dev.exact.c23.Native.decode;

final class ChatHistory {
    static final int OPEN = 4304;
    private static final int LIMIT = 1024 * 1024;
    private final Main main;
    private final View[] views;
    private final Forma style;
    private boolean selecting, destroyed;
    private Thread reader;

    ChatHistory(Main main, View[] views, Forma style) {
        this.main = main;
        this.views = views;
        this.style = style;
    }

    float split(int i, int parent, float fallback) {
        String width = style.prop(parent+1, "width");
        if (!width.endsWith("%") || width.equals("100%")) return fallback;
        float share = Forma.number(width.substring(0,width.length()-1));
        return i == parent+1 ? share : 100-share;
    }

    @SuppressWarnings("deprecation")
    boolean effect(String kind, JSONObject args) {
        if (kind.equals("scrollIntoView")) {
            String id = args.optString("id");
            if (!id.isEmpty()) {
                for (int i = 0; i < views.length; i++) {
                    if (views[i] instanceof Lists && id.equals(decode(Native.domId(i))) && Native.visible(i) != 0) {
                        ((Lists)views[i]).scrollIntoView(args.optString("key"), args.optString("block"),
                                args.optInt("offset"));
                        break;
                    }
                }
            }
            return true;
        }
        if (!kind.equals("openDocument")) return false;
        if (selecting || reader != null) return true;
        selecting = true;
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT)
                .addCategory(Intent.CATEGORY_OPENABLE).setType("application/json");
        try {
            main.startActivityForResult(intent, OPEN);
        } catch (android.content.ActivityNotFoundException | SecurityException unavailable) {
            views[0].post(() -> finish(null));
        }
        return true;
    }

    void destroy() {
        destroyed = true;
        if (reader != null) reader.interrupt();
    }

    private void finish(byte[] data) {
        selecting = false;
        reader = null;
        if (!destroyed && Native.openDocument(data) != 0) main.refreshRows();
    }

    private byte[] read(android.net.Uri document) {
        try (var stream = main.getContentResolver().openInputStream(document)) {
            if (stream == null) return null;
            ByteArrayOutputStream bytes = new ByteArrayOutputStream();
            byte[] chunk = new byte[8192];
            while (!Thread.currentThread().isInterrupted()) {
                int n = stream.read(chunk);
                if (n < 0) return bytes.toByteArray();
                if (n == 0 || n > LIMIT - bytes.size()) break;
                bytes.write(chunk, 0, n);
            }
        } catch (IOException | IllegalArgumentException | SecurityException unavailable) {
            return null;
        }
        return null;
    }

    void result(int requestCode, int resultCode, Intent data) {
        if (requestCode != OPEN || destroyed || reader != null) return;
        if (resultCode != Activity.RESULT_OK || data == null || data.getData() == null
                || !"content".equals(data.getData().getScheme())) {
            finish(null);
            return;
        }
        // Only the provider selected by the user. No persistent grants,
        // document paths, copied files or text in saved instance state.
        var document = data.getData();
        reader = new Thread(() -> {
            byte[] bytes = read(document);
            main.runOnUiThread(() -> finish(bytes));
        }, "Exact conversation import");
        reader.start();
    }

    boolean shortcut(KeyEvent event) {
        if (event.getAction() != KeyEvent.ACTION_DOWN) return false;
        int code = event.getKeyCode();
        String name;
        switch (code) {
            case KeyEvent.KEYCODE_F3: name = "F3"; break;
            case KeyEvent.KEYCODE_F5: name = "F5"; break;
            case KeyEvent.KEYCODE_MOVE_HOME: name = "Home"; break;
            case KeyEvent.KEYCODE_MOVE_END: name = "End"; break;
            case KeyEvent.KEYCODE_DPAD_UP: name = "ArrowUp"; break;
            case KeyEvent.KEYCODE_DPAD_DOWN: name = "ArrowDown"; break;
            case KeyEvent.KEYCODE_DPAD_LEFT: name = "ArrowLeft"; break;
            case KeyEvent.KEYCODE_DPAD_RIGHT: name = "ArrowRight"; break;
            case KeyEvent.KEYCODE_ESCAPE: name = "Escape"; break;
            case KeyEvent.KEYCODE_ENTER:
            case KeyEvent.KEYCODE_NUMPAD_ENTER:
                if (!event.isCtrlPressed()) return false;
                name = "Enter";
                break;
            default:
                if (!event.isCtrlPressed() || code < KeyEvent.KEYCODE_A || code > KeyEvent.KEYCODE_Z)
                    return false;
                name = Character.toString((char)('a' + code - KeyEvent.KEYCODE_A));
        }
        int modifiers = (event.isShiftPressed()?1:0) | (event.isCtrlPressed()?2:0)
                | (event.isAltPressed()?4:0) | (event.isMetaPressed()?8:0);
        return key(name, modifiers);
    }

    boolean key(String key, int modifiers) {
        if (Native.shortcut(0,key,modifiers) != 0 && Native.prevented()) {
            main.refreshRows();
            return true;
        }
        if ((modifiers & 12) != 0) return false;
        String shortcut = ((modifiers & 2) != 0 ? "Control+" : "") + ((modifiers & 1) != 0 ? "Shift+" : "")
                + (key.length() == 1 ? key.toUpperCase(Locale.ROOT) : key);
        for (int i = 0; i < views.length; i++) {
            View view = views[i];
            if (view != null && view.getVisibility() == View.VISIBLE && view.isEnabled()
                    && shortcut.equals(style.prop(i,"aria-keyshortcuts")) && view.performClick()) return true;
        }
        return false;
    }
}

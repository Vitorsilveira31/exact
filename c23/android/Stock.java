package dev.exact.c23;

import android.Manifest;
import android.app.Activity;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.pm.PackageManager;
import android.graphics.Bitmap;
import android.os.Bundle;
import android.util.AtomicFile;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileNotFoundException;
import java.io.FileOutputStream;
import java.io.IOException;
import java.util.Arrays;
import org.json.JSONException;
import org.json.JSONObject;

import static dev.exact.c23.Native.decode;
import static java.nio.charset.StandardCharsets.UTF_8;

final class Stock {
    static final int REQUEST = 4061;
    static final int SCANNED = 65536, UNAVAILABLE = 131072;

    interface Result { void report(int event, String value); }
    interface Scanner { Runnable start(FrameLayout frame, Result result); }
    interface Codes extends Scanner {
        Bitmap label(String text);
        String decode(byte[] y, int width, int height);
    }

    private final Activity activity;
    private final Forma style;
    private final Runnable refresh;
    final AtomicFile file;
    final Codes codes;
    Scanner scanner;
    java.util.function.Consumer<String> copy;
    private int waiting = -1, asked, camera = -1, generation;
    private boolean resumed;
    private FrameLayout box;
    private Runnable stop;

    Stock(Activity activity, Forma style, Runnable refresh, Bundle saved) {
        this.activity = activity;
        this.style = style;
        this.refresh = refresh;
        file = new AtomicFile(new File(activity.getFilesDir(), "stock-v1.json"));
        if (saved != null) {
            waiting = saved.getInt("stock.slot", -1);
            asked = saved.getInt("stock.token", 0);
        }
        // Only the Stocktake build links ZXing or packages the scanner.
        try {
            codes = (Codes) Class.forName("dev.exact.c23.Barcodes").getDeclaredConstructor().newInstance();
        } catch (ReflectiveOperationException e) {
            throw new IllegalStateException("Rebuild Stocktake with ZXing Core 3.5.3", e);
        }
        scanner = codes;
        copy = text -> activity.getSystemService(ClipboardManager.class)
                .setPrimaryClip(ClipData.newPlainText("Product code", text));
    }

    final class Label extends ImageView {
        private String last;
        Label() { super(activity); }
        void showCode(String code) {
            if (code.isEmpty() || code.equals(last)) return;
            setImageBitmap(codes.label(code));
            setContentDescription("Product code " + code);
            last = code;
        }
    }

    View create(int node) {
        String tag = decode(Native.tag(node));
        if (tag.equals("item-label")) return new Label();
        if (tag.equals("camera-box")) {
            camera = node;
            box = new FrameLayout(activity);
            return box;
        }
        if ("auto".equals(style.prop(node, "overflow-y"))) return new Orientation.Scroller(activity);
        if (Native.kind(node) == Native.COLUMN && "center".equals(style.prop(node, "align-items"))) {
            LinearLayout column = new LinearLayout(activity) {
                @Override protected void onLayout(boolean changed, int l, int t, int r, int b) {
                    super.onLayout(changed, l, t, r, b);
                    // The canvas keeps the half-pixel origin of odd-width labels.
                    float center = (getPaddingLeft() + getWidth() - getPaddingRight()) / 2f;
                    for (int i = 0; i < getChildCount(); i++) {
                        View child = getChildAt(i);
                        if (child instanceof Material.CanvasLabel) child.setX(center - child.getWidth() / 2f);
                    }
                }
            };
            column.setOrientation(LinearLayout.VERTICAL);
            return column;
        }
        return null;
    }

    private int inset(int node, String side, int fallback) {
        String value = style.prop(node, "padding-" + side);
        float padding = value.isEmpty() ? fallback : Forma.number(value);
        return Math.round(style.paddingEdge(node, side) + padding * activity.getResources().getDisplayMetrics().density);
    }

    void layout(int node, View view) {
        if (Native.kind(node) == Native.ROW && view instanceof LinearLayout && !style.has(node, "align-items")) {
            // Flex children with a definite height start at the row's top.
            LinearLayout row = (LinearLayout)view;
            row.setBaselineAligned(false);
            row.setVerticalGravity(Gravity.TOP);
            row.setClipChildren(false);
            // Only the native overlay clips to the control bounds. The canvas
            // must keep its full antialiased border under the overlay.
            if (row.getParent() instanceof ViewGroup) {
                ViewGroup parent = (ViewGroup)row.getParent();
                parent.setClipChildren(false);
                parent.setClipToPadding(false);
            }
        }
        if (!(view instanceof Material.Field) && !(Native.kind(node) == Native.BUTTON
                && "none".equals(style.prop(node, "appearance")))) return;
        // Android's native control backgrounds replace padding. Restore the
        // authored content inset inside the border after applying the style.
        int top = inset(node, "top", Native.paddingTop(node));
        int bottom = inset(node, "bottom", Native.padding(node));
        int horizontal = Native.paddingX(node);
        if (view instanceof Material.Field && view.getBackground() instanceof Forma.Surface) {
            String[] border = style.prop(node, "border").trim().split("\\s+", 3);
            if (border.length == 3 && "solid".equals(border[1]))
                ((Forma.Surface)view.getBackground()).canvasBox(style.paddingEdge(node, "top"),
                        style.color(node, border[2]), true);
        }
        view.setPadding(inset(node, "left", horizontal), top, inset(node, "right", horizontal), bottom);
        if (Native.height(node) > 0 && !"border-box".equals(style.prop(node, "box-sizing"))) {
            int height = Math.round(Native.height(node) * activity.getResources().getDisplayMetrics().density)
                    + top + bottom;
            if (view.getLayoutParams().height != height) {
                view.getLayoutParams().height = height;
                view.requestLayout();
            }
        }
    }

    void save(Bundle state) {
        state.putInt("stock.slot", waiting);
        state.putInt("stock.token", asked);
    }

    private boolean granted() {
        return activity.checkSelfPermission(Manifest.permission.CAMERA) == PackageManager.PERMISSION_GRANTED;
    }

    void active(boolean active) {
        resumed = active;
        sync();
    }

    void answered() {
        int i = waiting;
        waiting = -1;
        if (i >= 0 && reply(i, asked, granted())) refresh.run();
    }

    private static boolean reply(int slot, int token, boolean ok) {
        return Native.serviceReply(slot, token, Boolean.toString(ok).getBytes(UTF_8)) != 0;
    }

    private void preview() {
        boolean play = resumed && camera >= 0 && Native.visible(camera) != 0;
        if (play) box.setContentDescription("Product scanner");
        if (play && stop == null) {
            int id = ++generation;
            Result result = (event, value) -> box.post(() -> {
                if (id != generation || !resumed || Native.visible(camera) == 0) return;
                byte[] text = value.getBytes(UTF_8);
                if (text.length >= 4096 || value.indexOf('\0') >= 0) text = new byte[0];
                Native.clock();
                if (Native.event(camera, event, text) != 0) refresh.run();
            });
            if (granted()) stop = scanner.start(box, result);
            else result.report(UNAVAILABLE, "Camera unavailable");
        } else if (!play && stop != null) {
            generation++;
            stop.run();
            stop = null;
        }
    }

    void sync() {
        preview();
        if (!resumed) return;
        boolean changed = false;
        for (int slot = 0; slot < Native.serviceCount(); slot++) {
            int token = Native.serviceToken(slot);
            if (token <= 0) continue;
            switch (decode(Native.serviceName(slot))) {
                case "tally":
                    changed |= Native.stockCommit(slot, token, update(slot, token) ? 1 : 0) != 0;
                    break;
                case "copyLabel":
                    boolean ok = false;
                    try {
                        copy.accept(new JSONObject(decode(Native.serviceArgs(slot))).getString("text"));
                        ok = true;
                    } catch (JSONException | RuntimeException ignored) {}
                    changed |= reply(slot, token, ok);
                    break;
                case "requestCamera":
                    if (waiting == slot && asked == token) break;
                    if (granted()) changed |= reply(slot, token, true);
                    else {
                        waiting = slot;
                        asked = token;
                        try {
                            activity.requestPermissions(new String[]{Manifest.permission.CAMERA}, REQUEST);
                        } catch (RuntimeException denied) {
                            waiting = -1;
                            changed |= reply(slot, token, false);
                        }
                    }
                    break;
            }
        }
        if (changed) refresh.run();
    }

    private byte[] read() throws IOException {
        try (var in = file.openRead()) {
            ByteArrayOutputStream bytes = new ByteArrayOutputStream();
            byte[] block = new byte[4096];
            for (int n; (n = in.read(block)) >= 0;) {
                if (bytes.size() + n > Native.MAX_RESPONSE) throw new IOException("Oversized inventory");
                bytes.write(block, 0, n);
            }
            return bytes.toByteArray();
        } catch (FileNotFoundException e) {
            if (file.getBaseFile().exists()) throw e;
            return "[]".getBytes(UTF_8);
        }
    }

    // All calls are serialized on the document owner thread. The small
    // bounded document only changes after C has validated the entire input.
    private boolean update(int slot, int token) {
        FileOutputStream out = null;
        try {
            byte[] original = read();
            byte[] next = Native.stockUpdate(slot, token, original);
            if (next == null || next.length == 0) return false;
            if (Arrays.equals(original, next)) return true;
            out = file.startWrite();
            out.write(next);
            out.getFD().sync();
            file.finishWrite(out);
            out = null;
            return Arrays.equals(next, read());
        } catch (IOException | SecurityException e) {
            if (out != null) file.failWrite(out);
            return false;
        }
    }
}

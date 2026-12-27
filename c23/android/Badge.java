package dev.exact.c23;

import android.app.Activity;
import android.app.AlertDialog;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.ScaleGestureDetector;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.SeekBar;
import android.widget.TextView;

import java.util.UUID;
import static java.nio.charset.StandardCharsets.UTF_8;

/** Badge's local cropper. Keep the original provider's 960-pixel coordinate
 * space and 480-point artwork. No raster, editor token or photo leaves this process. */
final class Badge {
    private static final int WIDTH = 960;
    private static final String PREFIX = "v1/" + UUID.randomUUID() + "/";
    private final Activity activity;
    private final Runnable refresh;
    final Preview preview;
    private AlertDialog dialog;

    Badge(Activity activity, Runnable refresh) {
        this.activity = activity;
        this.refresh = refresh;
        preview = new Preview(false);
    }

    static final class Square {
        int x, y, width = WIDTH, turns;

        static Square decode(String token) {
            if (!token.startsWith(PREFIX)) return null;
            String[] parts = token.substring(PREFIX.length()).split("/", -1);
            if (parts.length != 4) return null;
            Square s = new Square();
            try {
                s.x = Integer.parseInt(parts[0]);
                s.y = Integer.parseInt(parts[1]);
                s.width = Integer.parseInt(parts[2]);
                s.turns = Integer.parseInt(parts[3]);
            } catch (NumberFormatException e) { return null; }
            return s.width >= WIDTH / 4 && s.width <= WIDTH && s.x >= 0 && s.y >= 0
                    && s.x <= WIDTH - s.width && s.y <= WIDTH - s.width
                    && s.turns >= 0 && s.turns <= 3 ? s : null;
        }

        String token() { return PREFIX + x + "/" + y + "/" + width + "/" + turns; }

        void pan(float dx, float dy) {
            x = Math.max(0, Math.min(WIDTH - width, Math.round(x - dx)));
            y = Math.max(0, Math.min(WIDTH - width, Math.round(y - dy)));
        }

        void zoom(float scale) {
            int w = Math.round(WIDTH / Math.max(1, Math.min(4, scale)));
            float delta = (w - width) / 2f;
            width = w;
            pan(delta, delta);
        }

        void rotate() {
            int old = x;
            x = WIDTH - y - width;
            y = old;
            turns = (turns + 1) % 4;
        }
    }

    final class Preview extends View {
        final boolean editing;
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Path clip = new Path();
        private String token;
        Square square = new Square();

        Preview(boolean editing) {
            super(activity);
            this.editing = editing;
            setContentDescription(editing ? "Move the illustration with the arrow keys or drag it" : "Badge preview");
            setFocusable(editing);
            setFocusableInTouchMode(editing);
        }

        void setCrop(String value) {
            if (value.equals(token)) return;
            Square crop = Square.decode(value);
            token = crop == null ? "" : value;
            square = crop == null ? new Square() : crop;
            invalidate();
        }

        @Override protected void onDraw(Canvas c) {
            int w = getWidth(), h = getHeight();
            float side = Math.min(w, h), r = side / 2f;
            c.save();
            c.translate(w / 2f, h / 2f);
            clip.reset();
            clip.addCircle(0, 0, r, Path.Direction.CW);
            c.save();
            if (!editing && !token.isEmpty()) c.clipPath(clip);
            c.translate(-r, -r);
            c.scale(side / square.width, side / square.width);
            c.translate(480 - square.x, 480 - square.y);
            c.rotate(90 * square.turns);
            c.scale(2, 2);
            c.translate(-240, -240);
            c.clipRect(0, 0, 480, 480);
            midnight(c, paint);
            c.restore();
            if (editing) {
                c.save();
                c.clipOutPath(clip);
                c.drawColor(0xa808051a);
                c.restore();
                paint.setColor(0xffffffff);
                paint.setStyle(Paint.Style.STROKE);
                paint.setStrokeWidth(2 * getResources().getDisplayMetrics().density);
                c.drawCircle(0, 0, r, paint);
            }
            c.restore();
        }

        @Override public boolean onKeyDown(int key, KeyEvent e) {
            if (!editing) return false;
            switch (key) {
                case KeyEvent.KEYCODE_DPAD_LEFT: square.pan(-12, 0); break;
                case KeyEvent.KEYCODE_DPAD_RIGHT: square.pan(12, 0); break;
                case KeyEvent.KEYCODE_DPAD_UP: square.pan(0, -12); break;
                case KeyEvent.KEYCODE_DPAD_DOWN: square.pan(0, 12); break;
                default: return super.onKeyDown(key, e);
            }
            invalidate();
            return true;
        }

        void bind(SeekBar zoom) {
            var scale = new ScaleGestureDetector(activity, new ScaleGestureDetector.SimpleOnScaleGestureListener() {
                float factor;
                @Override public boolean onScaleBegin(ScaleGestureDetector detector) {
                    factor = 1 + zoom.getProgress() / 20f;
                    return true;
                }
                @Override public boolean onScale(ScaleGestureDetector detector) {
                    factor = Math.min(4, Math.max(1, factor * detector.getScaleFactor()));
                    zoom.setProgress(Math.round((factor - 1) * 20));
                    return true;
                }
            });
            setOnGenericMotionListener((v, event) -> {
                if (event.getActionMasked() != MotionEvent.ACTION_SCROLL) return false;
                zoom.setProgress(zoom.getProgress() + Math.round(5 * event.getAxisValue(MotionEvent.AXIS_VSCROLL)));
                return true;
            });
            setOnTouchListener(new OnTouchListener() {
                float x, y;
                @Override public boolean onTouch(View view, MotionEvent event) {
                    scale.onTouchEvent(event);
                    int i = event.getActionMasked() == MotionEvent.ACTION_POINTER_UP && event.getActionIndex() == 0 ? 1 : 0;
                    if (event.getActionMasked() == MotionEvent.ACTION_DOWN) requestFocus();
                    if (event.getActionMasked() == MotionEvent.ACTION_MOVE && event.getPointerCount() == 1) {
                        float k = square.width / (float)Math.max(1, Math.min(getWidth(), getHeight()));
                        square.pan((event.getX() - x) * k, (event.getY() - y) * k);
                        invalidate();
                    }
                    x = event.getX(i);
                    y = event.getY(i);
                    return true;
                }
            });
        }
    }

    void sync() {
        if (dialog != null) return;
        for (int i = 0; i < Native.serviceCount(); i++) {
            int token = Native.serviceToken(i);
            if (token > 0 && "edit".equals(Native.decode(Native.serviceName(i)))) {
                edit(i, token);
                return;
            }
        }
    }

    void destroy() {
        if (dialog != null) dialog.dismiss();
        dialog = null;
    }

    private void finish(int slot, int token, Square crop) {
        if (dialog == null) return;
        dialog = null;
        String value = crop == null ? "" : crop.token();
        String size = crop == null ? "" : crop.width + " × " + crop.width + " px";
        String result = "{\"token\":\"" + value + "\",\"size\":\"" + size + "\"}";
        if (Native.serviceReply(slot, token, result.getBytes(UTF_8)) != 0) refresh.run();
    }

    private int dp(int points) { return Math.round(points * activity.getResources().getDisplayMetrics().density); }

    private void edit(int slot, int token) {
        LinearLayout panel = new LinearLayout(activity);
        panel.setOrientation(LinearLayout.VERTICAL);
        panel.setPadding(dp(16), dp(16), dp(16), dp(16));
        Preview area = new Preview(true);
        area.setTag("crop");
        int size = activity.getResources().getDisplayMetrics().widthPixels - dp(88);
        panel.addView(area, new LinearLayout.LayoutParams(-1, Math.max(dp(196), Math.min(dp(420), size)), 1));
        LinearLayout row = new LinearLayout(activity);
        row.setGravity(Gravity.CENTER_VERTICAL);
        var params = new LinearLayout.LayoutParams(-1, -2);
        params.topMargin = dp(12);
        panel.addView(row, params);
        Button rotate = new Button(activity);
        rotate.setTag("rotate");
        rotate.setText("Rotate");
        rotate.setAllCaps(false);
        rotate.setOnClickListener(v -> {
            area.square.rotate();
            area.invalidate();
        });
        row.addView(rotate);
        TextView hint = new TextView(activity);
        hint.setText("Zoom");
        row.addView(hint);
        TextView dimension = new TextView(activity);
        dimension.setText("960 px");
        SeekBar zoom = new SeekBar(activity);
        zoom.setTag("zoom");
        zoom.setContentDescription("Zoom");
        zoom.setMax(60);
        zoom.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            @Override public void onProgressChanged(SeekBar view, int value, boolean user) {
                area.square.zoom(1 + value / 20f);
                dimension.setText(area.square.width + " px");
                area.invalidate();
            }
            @Override public void onStartTrackingTouch(SeekBar view) {}
            @Override public void onStopTrackingTouch(SeekBar view) {}
        });
        area.bind(zoom);
        row.addView(zoom, new LinearLayout.LayoutParams(0, -2, 1));
        row.addView(dimension);
        dialog = new AlertDialog.Builder(activity).setTitle("Crop badge").setView(panel)
                .setPositiveButton("Done", (d, which) -> finish(slot, token, area.square))
                .setNegativeButton("Cancel", (d, which) -> finish(slot, token, null))
                .setOnCancelListener(d -> finish(slot, token, null)).create();
        dialog.show();
    }

    private static void oval(Canvas c, Paint p, int color, float x, float y, float w, float h) {
        p.setStyle(Paint.Style.FILL);
        p.setColor(color);
        c.drawOval(x - w / 2, y - h / 2, x + w / 2, y + h / 2, p);
    }

    private static void polygon(Canvas c, Paint p, int color, float... xy) {
        Path path = new Path();
        path.moveTo(xy[0], xy[1]);
        for (int i = 2; i < xy.length; i += 2) path.lineTo(xy[i], xy[i + 1]);
        path.close();
        p.setStyle(Paint.Style.FILL);
        p.setColor(color);
        c.drawPath(path, p);
    }

    // Original Midnight illustration from apps/badge/modules/cropper.
    private static void midnight(Canvas c, Paint p) {
        int fur = 0xff212137, cream = 0xfffff6c8, peach = 0xffffbba6, mint = 0xff80e2c1;
        c.drawColor(0xfffcd55a);
        for (int[] star : new int[][]{{53,110,20},{235,58,14},{430,157,12},{52,349,11},{402,380,24},{95,434,9}}) {
            float x = star[0], y = star[1], r = star[2];
            polygon(c, p, cream, x,y-r*1.4f, x+r*.25f,y-r*.3f, x+r,y, x+r*.25f,y+r*.3f,
                    x,y+r*1.4f, x-r*.25f,y+r*.3f, x-r,y, x-r*.25f,y-r*.3f);
        }
        oval(c, p, fur, 240,467,276,330);
        c.save();
        c.clipRect(0,380,480,480);
        oval(c,p,0xfff35d3f,240,467,276,330);
        Path shirt = new Path();
        shirt.addOval(102,302,378,632,Path.Direction.CW);
        c.clipPath(shirt);
        p.setColor(cream);
        for (int y = 399; y <= 471; y += 36) c.drawRect(0,y,480,y+12,p);
        c.restore();
        polygon(c,p,fur,95,213,117,66,224,147);
        polygon(c,p,fur,256,147,363,66,385,213);
        polygon(c,p,peach,122,172,133,106,188,148);
        polygon(c,p,peach,292,148,347,106,358,172);
        oval(c,p,fur,240,240,319,239);
        p.setStrokeCap(Paint.Cap.ROUND);
        p.setStrokeWidth(4);
        for (int sign = -1; sign <= 1; sign += 2) {
            p.setColor(fur);
            for (int s = -1; s <= 1; s++) c.drawLine(240+sign*115,282+s*11,240+sign*200,284+s*31,p);
            int x = 240 + sign*70;
            oval(c,p,mint,x,232,122,122);
            oval(c,p,fur,x,232,105,105);
            oval(c,p,cream,x,232,87,87);
            oval(c,p,fur,x+7,226,38,72);
            oval(c,p,0xffffffff,x+13,208,12,12);
        }
        p.setColor(mint);
        c.drawRect(228,226,252,235,p);
        polygon(c,p,peach,224,275,256,275,240,292);
        p.setColor(cream);
        p.setStyle(Paint.Style.STROKE);
        for (int x = 227; x <= 253; x += 26) c.drawArc(x-13,280,x+13,306,0,180,false,p);
    }
}

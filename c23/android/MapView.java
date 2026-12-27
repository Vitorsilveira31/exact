package dev.exact.c23;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.net.http.HttpResponseCache;
import android.os.Bundle;
import android.os.SystemClock;
import android.util.LruCache;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.ScaleGestureDetector;
import android.view.View;
import android.view.ViewConfiguration;
import android.widget.FrameLayout;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.util.HashSet;
import java.util.LinkedHashMap;
import java.util.Locale;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import javax.net.ssl.HttpsURLConnection;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

// The original app also publishes an OSM tile template. Use the same
// projection, attribution and camera Contract without requiring Google Play.
final class MapView extends FrameLayout {
    interface Tiles { Bitmap load(String url) throws IOException; }

    private static final String OSM = "https://tile.openstreetmap.org/{z}/{x}/{y}.png";
    private static final class WebTiles implements Tiles {
        private final File directory;
        WebTiles(Context context) { directory = new File(context.getCacheDir(), "map-tiles"); }

        private synchronized void ensureCache() throws IOException {
            if (HttpResponseCache.getInstalled() == null)
                HttpResponseCache.install(directory, 24L * 1024 * 1024);
        }

        @Override public Bitmap load(String url) throws IOException {
            ensureCache();
            HttpsURLConnection http = (HttpsURLConnection)new URL(url).openConnection();
            http.setConnectTimeout(10000);
            http.setReadTimeout(10000);
            http.setInstanceFollowRedirects(false);
            http.setUseCaches(true);
            http.setRequestProperty("User-Agent", "Exact-C23-MapDemo/1.0 (dev.exact.c23; Android)");
            try {
                if (http.getResponseCode() != 200) return null;
                try (InputStream in = http.getInputStream()) {
                    ByteArrayOutputStream bytes = new ByteArrayOutputStream();
                    byte[] buffer = new byte[8192];
                    for (int n; (n = in.read(buffer)) != -1;) {
                        if (bytes.size() + n > 1024 * 1024) return null;
                        bytes.write(buffer, 0, n);
                    }
                    byte[] png = bytes.toByteArray();
                    BitmapFactory.Options bounds = new BitmapFactory.Options();
                    bounds.inJustDecodeBounds = true;
                    BitmapFactory.decodeByteArray(png, 0, png.length, bounds);
                    if (bounds.outWidth != 256 || bounds.outHeight != 256) return null;
                    return BitmapFactory.decodeByteArray(png, 0, png.length);
                }
            } finally {
                http.disconnect();
            }
        }
    }

    private final int node;
    private final float density, slop;
    private final Runnable refresh;
    private final ScaleGestureDetector pinch;
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final RectF tileRect = new RectF();
    private final Tiles source;
    private final ExecutorService workers = Executors.newFixedThreadPool(2);
    private final LruCache<String, Bitmap> cache = new LruCache<>(48);
    private final LruCache<String, Long> failures = new LruCache<>(48);
    private final HashSet<String> pending = new HashSet<>();
    private final LinkedHashMap<String, Marker> markers = new LinkedHashMap<>();
    private final String credit, template;
    private final int maxZoom;
    private String latitude, longitude, level, encoded, selected = "";
    private double x, y, zoom;
    private float startX, startY, lastX, lastY;
    private boolean dragging, scaling, destroyed;

    MapView(Context context, int node, Tiles tiles, Runnable refresh) {
        super(context);
        this.node = node;
        this.refresh = refresh;
        density = getResources().getDisplayMetrics().density;
        slop = ViewConfiguration.get(context).getScaledTouchSlop();
        source = tiles == null ? new WebTiles(context) : tiles;
        JSONObject config;
        try { config = new JSONObject(Native.decode(Native.mapConfig())); }
        catch (JSONException e) { config = new JSONObject(); }
        credit = config.optString("attribution");
        template = config.optString("tiles");
        maxZoom = Math.max(3, Math.min(19, config.optInt("maxZoom", 19)));
        setFocusable(true);
        setClickable(true);
        setWillNotDraw(false);
        pinch = new ScaleGestureDetector(context, new ScaleGestureDetector.SimpleOnScaleGestureListener() {
            @Override public boolean onScale(ScaleGestureDetector detector) {
                float factor = detector.getScaleFactor();
                if (Float.isFinite(factor) && factor > 0)
                    zoomBy(Math.log(factor) / Math.log(2), detector.getFocusX(), detector.getFocusY());
                return true;
            }
        });
        pinch.setQuickScaleEnabled(false);
    }

    void destroy() {
        destroyed = true;
        workers.shutdownNow();
        cache.evictAll();
        removeCallbacks(report);
    }

    void save(Bundle bundle) {
        bundle.putDoubleArray("map." + node, new double[]{x, y, zoom});
    }

    void restore(Bundle state) {
        double[] camera = state.getDoubleArray("map." + node);
        if (camera != null && camera.length == 3) {
            x = camera[0];
            y = camera[1];
            zoom = camera[2];
            changed();
        }
    }

    // Store world coordinates as fractions, independent of density and zoom.
    private static double v(double lat) {
        double s = Math.sin(Math.toRadians(Math.max(-85.05, Math.min(85.05, lat))));
        return .5 - Math.log((1 + s) / (1 - s)) / (4 * Math.PI);
    }
    private static double u(double lon) { return (lon + 180) / 360; }
    private double world() { return density * 256 * Math.pow(2, zoom); }

    void update(Forma forma) {
        String lat = forma.prop(node, "latitude"), lon = forma.prop(node, "longitude");
        String z = forma.prop(node, "zoomLevel");
        if (!lat.equals(latitude)) y = v(Double.parseDouble(latitude = lat));
        if (!lon.equals(longitude)) x = u(Double.parseDouble(longitude = lon));
        if (!z.equals(level)) zoom = Math.max(3, Math.min(maxZoom, Double.parseDouble(level = z)));
        String data = forma.prop(node, "markers");
        String selection = forma.prop(node, "selected");
        if (!data.equals(encoded) || !selection.equals(selected)) {
            selected = selection;
            encoded = data;
            try {
                JSONArray rows = new JSONArray(data);
                HashSet<String> seen = new HashSet<>();
                for (int j = 0; j < rows.length(); j++) {
                    JSONObject record = rows.getJSONObject(j);
                    String id = record.getString("id");
                    if (!seen.add(id)) continue;
                    Marker marker = markers.get(id);
                    if (marker == null) {
                        marker = new Marker(id);
                        addView(marker);
                        markers.put(id, marker);
                    }
                    marker.bind(record, forma);
                }
                for (String id : new HashSet<>(markers.keySet()))
                    if (!seen.contains(id)) removeView(markers.remove(id));
            } catch (JSONException ignored) {
                removeAllViews();
                markers.clear();
            }
        }
        changed();
    }

    private void changed() {
        x -= Math.floor(x);
        y = Math.max(0, Math.min(1, y));
        requestLayout();
        invalidate();
    }

    @Override protected void onLayout(boolean changed, int l, int t, int r, int b) {
        for (Marker marker : markers.values()) {
            double dx = marker.lon - x;
            dx -= Math.rint(dx);
            int left = Math.round((getWidth() - marker.getMeasuredWidth()) / 2f + (float)(dx * world()));
            int top = Math.round(getHeight() / 2f + (float)((marker.lat - y) * world())
                    - marker.getMeasuredHeight() * (marker.badge ? .5f : 1f));
            marker.layout(left, top, left + marker.getMeasuredWidth(), top + marker.getMeasuredHeight());
        }
    }

    private void load(String url) {
        if (destroyed || dragging || scaling || pending.size() >= 16 || pending.contains(url)) return;
        Long failed = failures.get(url);
        if (failed != null && SystemClock.elapsedRealtime() - failed < 60000) return;
        pending.add(url);
        workers.execute(() -> {
            Bitmap image = null;
            try { image = source.load(url); }
            catch (IOException | RuntimeException ignored) { /* Keep the map interactive while offline. */ }
            Bitmap result = image;
            post(() -> {
                if (destroyed) return;
                pending.remove(url);
                if (result != null) cache.put(url, result);
                else failures.put(url, SystemClock.elapsedRealtime());
                invalidate();
            });
        });
    }

    @Override protected void onDraw(Canvas canvas) {
        canvas.drawColor(0xffe7ebef);
        if (!OSM.equals(template)) return;
        int z = (int)Math.round(zoom), n = 1 << z;
        double span = world() / n;
        double left = x * n - getWidth() / 2 / span, top = y * n - getHeight() / 2 / span;
        int bottom = Math.min(n - 1, (int)Math.floor(top + getHeight() / span));
        int right = (int)Math.floor(left + getWidth() / span);
        for (int ty = Math.max(0, (int)Math.floor(top)); ty <= bottom; ty++) {
            for (int tx = (int)Math.floor(left); tx <= right; tx++) {
                String url = template.replace("{z}", Integer.toString(z))
                        .replace("{x}", Integer.toString(Math.floorMod(tx, n))).replace("{y}", Integer.toString(ty));
                Bitmap tile = cache.get(url);
                if (tile == null) load(url);
                else {
                    tileRect.set(Math.round((tx - left) * span), Math.round((ty - top) * span),
                            Math.round((tx + 1 - left) * span), Math.round((ty + 1 - top) * span));
                    canvas.drawBitmap(tile, null, tileRect, paint);
                }
            }
        }
    }

    @Override protected void dispatchDraw(Canvas canvas) {
        super.dispatchDraw(canvas);
        Marker active = markers.get(selected);
        if (active != null && !active.title.isEmpty()) {
            paint.setTextSize(13 * density);
            paint.setTypeface(Typeface.DEFAULT_BOLD);
            float half = Math.min(getWidth() / 2f, paint.measureText(active.title) / 2 + 10 * density);
            float cx = (active.getLeft() + active.getRight()) / 2f, cy = active.getTop() - 17 * density;
            paint.setColor(Color.WHITE);
            canvas.drawRoundRect(cx - half, cy - 14 * density, cx + half, cy + 14 * density,
                    6 * density, 6 * density, paint);
            paint.setColor(0xff15171c);
            canvas.drawText(active.title, cx - paint.measureText(active.title) / 2, cy + 4 * density, paint);
        }
        paint.setTextSize(11 * density);
        paint.setTypeface(Typeface.DEFAULT);
        paint.setColor(0xe6ffffff);
        float start = getWidth() - paint.measureText(credit) - 12 * density;
        canvas.drawRect(start, getHeight() - 17 * density, getWidth(), getHeight(), paint);
        paint.setColor(0xff333333);
        canvas.drawText(credit, start + 6 * density, getHeight() - 4 * density, paint);
    }

    private void send(int type, String data) {
        if (!destroyed && Native.event(node, type, data.getBytes(StandardCharsets.UTF_8)) != 0)
            refresh.run();
    }

    private void select(String id) {
        if (!id.equals(selected)) send(Native.CHANGE, id);
    }

    private final Runnable report = this::report;
    private void report() {
        removeCallbacks(report);
        double lat = Math.toDegrees(Math.atan(Math.sinh(Math.PI * (1 - 2 * y))));
        send(Native.MOVEEND, String.format(Locale.ROOT,
                "{\"latitude\":%.6f,\"longitude\":%.6f,\"zoom\":%.3f}", lat, x * 360 - 180, zoom));
    }

    private void zoomBy(double delta, float fx, float fy) {
        double prior = world();
        zoom = Math.max(3, Math.min(maxZoom, zoom + delta));
        x += (fx - getWidth() / 2f) * (1 / prior - 1 / world());
        y += (fy - getHeight() / 2f) * (1 / prior - 1 / world());
        changed();
    }

    @Override public boolean dispatchTouchEvent(MotionEvent e) {
        int action = e.getActionMasked();
        if (action == MotionEvent.ACTION_DOWN) {
            removeCallbacks(report);
            startX = lastX = e.getX();
            startY = lastY = e.getY();
            dragging = scaling = false;
            getParent().requestDisallowInterceptTouchEvent(true);
        }
        if (e.getPointerCount() > 1) scaling = true;
        pinch.onTouchEvent(e);
        if (action == MotionEvent.ACTION_MOVE && !scaling) {
            if (Math.hypot(e.getX() - startX, e.getY() - startY) > slop) dragging = true;
            if (dragging) {
                x += (lastX - e.getX()) / world();
                y += (lastY - e.getY()) / world();
                lastX = e.getX();
                lastY = e.getY();
                changed();
            }
        }
        boolean handled = super.dispatchTouchEvent(e);
        if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
            getParent().requestDisallowInterceptTouchEvent(false);
            if (dragging || scaling) {
                dragging = scaling = false;
                invalidate();
                report();
            }
        }
        return handled;
    }

    @Override public boolean onInterceptTouchEvent(MotionEvent event) {
        return dragging || scaling;
    }
    @Override public boolean onTouchEvent(MotionEvent event) {
        if (!dragging && !scaling && event.getActionMasked() == MotionEvent.ACTION_UP) performClick();
        return true;
    }
    @Override public boolean performClick() {
        super.performClick();
        select("");
        return true;
    }

    @Override public boolean onGenericMotionEvent(MotionEvent e) {
        if (e.getActionMasked() != MotionEvent.ACTION_SCROLL) return super.onGenericMotionEvent(e);
        zoomBy(e.getAxisValue(MotionEvent.AXIS_VSCROLL), e.getX(), e.getY());
        removeCallbacks(report);
        postDelayed(report, 120);
        return true;
    }

    @Override public boolean onKeyDown(int code, KeyEvent event) {
        double d = 72 * density / world();
        switch (code) {
            case KeyEvent.KEYCODE_DPAD_LEFT: x -= d; break;
            case KeyEvent.KEYCODE_DPAD_RIGHT: x += d; break;
            case KeyEvent.KEYCODE_DPAD_UP: y -= d; break;
            case KeyEvent.KEYCODE_DPAD_DOWN: y += d; break;
            case KeyEvent.KEYCODE_PLUS:
            case KeyEvent.KEYCODE_EQUALS: zoomBy(1, getWidth() / 2f, getHeight() / 2f); break;
            case KeyEvent.KEYCODE_MINUS: zoomBy(-1, getWidth() / 2f, getHeight() / 2f); break;
            default: return super.onKeyDown(code, event);
        }
        changed();
        report();
        return true;
    }

    private final class Marker extends View {
        private final String id;
        private final Paint ink = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Path pin = new Path();
        private String title, label;
        private boolean badge;
        private double lat, lon;
        private int fill, border, text;
        private float width;

        Marker(String id) {
            super(MapView.this.getContext());
            this.id = id;
            setFocusable(true);
            setOnClickListener(v -> select(id));
            ink.setTextSize(13 * density);
            ink.setTypeface(Typeface.DEFAULT_BOLD);
            ink.setTextAlign(Paint.Align.CENTER);
            pin.moveTo(14, 37);
            pin.cubicTo(14, 37, 27, 22, 27, 13.5f);
            pin.arcTo(new RectF(1, .5f, 27, 26.5f), 0, -180);
            pin.cubicTo(1, 22, 14, 37, 14, 37);
            pin.close();
        }

        private int color(Forma forma, JSONObject spec, JSONObject active, String key, String fallback) {
            String value = active != null && !active.isNull(key) ? active.optString(key)
                    : !spec.isNull(key) ? spec.optString(key) : fallback;
            return forma.color(node, value);
        }

        void bind(JSONObject record, Forma forma) throws JSONException {
            lat = v(record.getDouble("latitude"));
            lon = u(record.getDouble("longitude"));
            title = record.isNull("title") ? "" : record.getString("title");
            JSONObject spec = record.optJSONObject("badge");
            label = spec == null ? "" : spec.optString("label").trim();
            badge = !label.isEmpty();
            boolean active = selected.equals(id);
            setSelected(active);
            setTranslationZ(active ? 100 : (float)record.optDouble("zIndex", 0));
            setContentDescription(title.isEmpty() ? (badge ? label : id) : badge ? title + ", " + label : title);
            if (badge) {
                JSONObject on = active ? spec.optJSONObject("selected") : null;
                String surface = "light-dark(#ffffff, #1f242c)", foreground = "light-dark(#15171c, #f5f7fa)";
                fill = color(forma, spec, on, "backgroundColor", active ? foreground : surface);
                border = color(forma, spec, on, "borderColor", active ? foreground : "light-dark(#d9dce0, #424750)");
                text = color(forma, spec, on, "color", active ? surface : foreground);
                width = Math.min(180 * density, ink.measureText(label) + 20 * density) * (active ? 1.06f : 1);
            } else width = 0;
            requestLayout();
            invalidate();
        }

        @Override public CharSequence getAccessibilityClassName() { return "android.widget.Button"; }

        @Override protected void onMeasure(int widthSpec, int heightSpec) {
            setMeasuredDimension(Math.round(Math.max(44 * density, width + 6 * density)), Math.round(44 * density));
        }

        @Override protected void onDraw(Canvas c) {
            float cx = getWidth() / 2f, cy = getHeight() / 2f;
            if (badge) {
                float half = (isSelected() ? 15 : 14) * density;
                ink.setStyle(Paint.Style.FILL);
                ink.setColor(border);
                c.drawRoundRect(cx - width / 2, cy - half, cx + width / 2, cy + half, half, half, ink);
                ink.setColor(fill);
                c.drawRoundRect(cx - width / 2 + density, cy - half + density,
                        cx + width / 2 - density, cy + half - density, half, half, ink);
                ink.setColor(text);
                c.drawText(label, cx, cy - (ink.ascent() + ink.descent()) / 2, ink);
            } else {
                c.save();
                float scale = density * (isSelected() ? 42 : 36) / 38;
                c.translate(cx - 14 * scale, getHeight() - 38 * scale);
                c.scale(scale, scale);
                ink.setStyle(Paint.Style.FILL);
                ink.setColor(isSelected() ? 0xffc22a1f : 0xffea4335);
                c.drawPath(pin, ink);
                ink.setColor(Color.WHITE);
                c.drawCircle(14, 13.5f, 4.5f, ink);
                ink.setStyle(Paint.Style.STROKE);
                ink.setStrokeWidth(2);
                c.drawPath(pin, ink);
                c.restore();
            }
            if (isFocused()) {
                ink.setStyle(Paint.Style.STROKE);
                ink.setColor(0xff0a66ff);
                ink.setStrokeWidth(2 * density);
                c.drawRoundRect(density, density, getWidth() - density, getHeight() - density,
                        12 * density, 12 * density, ink);
            }
        }
    }
}

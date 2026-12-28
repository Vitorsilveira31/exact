package dev.exact.c23;

import android.content.Context;
import android.content.res.ColorStateList;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.ImageDecoder;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.drawable.BitmapDrawable;
import android.graphics.drawable.ShapeDrawable;
import android.graphics.drawable.shapes.PathShape;
import android.os.Handler;
import android.os.Looper;
import android.util.DisplayMetrics;
import android.util.LruCache;
import android.widget.ImageView;

import java.io.BufferedInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.concurrent.ArrayBlockingQueue;
import java.util.concurrent.Future;
import java.util.concurrent.ThreadPoolExecutor;
import java.util.concurrent.TimeUnit;

import static dev.exact.c23.Native.decode;

// The fixture's plain HTTP origin is fixed at build time. It doesn't grant the
// JSON response permission to connect to an arbitrary host, port or path.
final class Images {
    private static final String ORIGIN = "http://127.0.0.1:1";
    static final String ROWS = ORIGIN + "/rows";
    private static final int MAX_IMAGE = 4 * 1024 * 1024;
    private static final int LOAD = 16384, ERROR = 32768;
    private final Handler main = new Handler(Looper.getMainLooper());
    private final ThreadPoolExecutor workers = new ThreadPoolExecutor(3, 3, 30, TimeUnit.SECONDS,
            new ArrayBlockingQueue<>(20));
    private final HashMap<String, Read> active = new HashMap<>();
    private final LruCache<String, Bitmap> decoded = new LruCache<String, Bitmap>(16 * 1024 * 1024) {
        @Override protected int sizeOf(String key, Bitmap image) { return image.getAllocationByteCount(); }
    };
    private final Context context;
    private final Streams.Factory sockets;
    private final Forma forma;
    private final Runnable refresh;
    private boolean destroyed;

    Images(Context context, Streams.Factory sockets, Forma forma, Runnable refresh) {
        this.context = context;
        this.sockets = sockets;
        this.forma = forma;
        this.refresh = refresh;
        workers.allowCoreThreadTimeOut(true);
    }

    void destroy() {
        destroyed = true;
        for (Read read : active.values()) read.cancel();
        active.clear();
        decoded.evictAll();
        workers.shutdownNow();
        main.removeCallbacksAndMessages(null);
    }

    private static byte[] get(Socket endpoint, String path, int limit, Read image, String extensionHeaders) throws IOException {
        endpoint.connect(new InetSocketAddress(InetAddress.getByAddress(new byte[]{127, 0, 0, 1}), 1), 5000);
        endpoint.setSoTimeout(10000);
        String request = "GET " + path + " HTTP/1.1\r\nHost: 127.0.0.1:1\r\nConnection: close\r\nAccept: "
                + (image == null ? "application/json" : "image/*") + "\r\n" + extensionHeaders + "\r\n";
        var out = endpoint.getOutputStream();
        out.write(request.getBytes(StandardCharsets.US_ASCII));
        out.flush();
        InputStream in = new BufferedInputStream(endpoint.getInputStream());
        int status = Streams.status(in);
        if (status != 200) throw new IOException("HTTP " + status);
        var headers = Streams.headers(in);
        if (image != null)
            image.store = !headers.getOrDefault("cache-control", "").toLowerCase(java.util.Locale.ROOT)
                    .contains("no-store");
        byte[] body;
        try {
            body = Storm.body(in, headers, limit);
        } catch (NumberFormatException e) {
            throw new IOException("Bad response", e);
        }
        if (body.length > limit) throw new IOException("Response too large");
        return body;
    }

    static byte[] rows(Streams.Factory factory, Native.Headers headers) throws IOException {
        try (Socket socket = factory.create()) {
            return get(socket, "/rows", Native.MAX_RESPONSE, null, headers.lines());
        }
    }

    private static Bitmap bitmap(byte[] bytes) throws IOException {
        return bitmap(bytes, false);
    }

    private static Bitmap bitmap(byte[] bytes, boolean embedded) throws IOException {
        BitmapFactory.Options opts = new BitmapFactory.Options();
        opts.inJustDecodeBounds = true;
        BitmapFactory.decodeByteArray(bytes, 0, bytes.length, opts);
        if (opts.outWidth <= 0 || opts.outHeight <= 0 || opts.outWidth > 8192 || opts.outHeight > 8192)
            throw new IOException("Unsupported image size");
        if (embedded && ((long)opts.outWidth*opts.outHeight > 4_000_000
                || !("image/png".equals(opts.outMimeType) || "image/jpeg".equals(opts.outMimeType)
                || "image/webp".equals(opts.outMimeType)))) throw new IOException("Unsupported image");
        opts.inJustDecodeBounds = false;
        opts.inSampleSize = 1;
        while ((long)(opts.outWidth / opts.inSampleSize) * (opts.outHeight / opts.inSampleSize) > 2_000_000)
            opts.inSampleSize *= 2;
        Bitmap result = ImageDecoder.decodeBitmap(ImageDecoder.createSource(ByteBuffer.wrap(bytes)),
                (decoder, info, source) -> {
                    decoder.setAllocator(ImageDecoder.ALLOCATOR_SOFTWARE);
                    decoder.setMemorySizePolicy(ImageDecoder.MEMORY_POLICY_LOW_RAM);
                    if (opts.inSampleSize > 1) decoder.setTargetSampleSize(opts.inSampleSize);
                });
        // Preserve the intrinsic size in logical pixels after downsampling.
        result.setDensity(DisplayMetrics.DENSITY_DEFAULT / opts.inSampleSize);
        return result;
    }

    private final class Read implements Runnable {
        final String key;
        final byte[] asset;
        final ArrayList<Photo> waiting = new ArrayList<>();
        volatile Socket socket;
        Future<?> future;
        boolean store = true;

        Read(String key, byte[] asset) {
            this.key = key;
            this.asset = asset;
        }

        void cancel() {
            future.cancel(true);
            Socket current = socket;
            if (current != null) try { current.close(); } catch (IOException ignored) {}
        }

        private Bitmap fetch() throws IOException {
            if (history) {
                if (key.length() > 1048576 || !(key.startsWith("data:image/png;base64,")
                        || key.startsWith("data:image/jpeg;base64,") || key.startsWith("data:image/webp;base64,")))
                    throw new IOException("Unsupported embedded image");
                try {
                    return bitmap(android.util.Base64.decode(key.substring(key.indexOf(',')+1),
                            android.util.Base64.DEFAULT), true);
                } catch (IllegalArgumentException malformed) { throw new IOException("Invalid embedded image"); }
            }
            if (asset != null) return bitmap(asset);
            if (!(key.equals(ORIGIN + "/fast") || key.equals(ORIGIN + "/fail")
                    || key.equals(ORIGIN + "/slow") || key.equals(ORIGIN + "/image")))
                throw new IOException("Unsupported image source");
            try (Socket endpoint = sockets.create()) {
                socket = endpoint;
                if (Thread.currentThread().isInterrupted()) throw new IOException("Cancelled");
                return bitmap(get(endpoint, key.substring(ORIGIN.length()), MAX_IMAGE, this, ""));
            }
        }

        @Override public void run() {
            try {
                Bitmap data = fetch();
                main.post(() -> finish(data));
            } catch (IOException | SecurityException failure) {
                main.post(() -> finish(null));
            }
        }

        private void finish(Bitmap data) {
            if (destroyed || active.get(key) != this) return;
            active.remove(key);
            if (data != null && store) decoded.put(key, data);
            for (Photo view : waiting) {
                view.pending = null;
                view.complete(data);
            }
        }
    }

    private final boolean history = Native.chatHistory();

    final class Photo extends ImageView {
        final int node;
        private String address = "";
        private Read pending;
        private int generation;

        Photo(int node) {
            super(context);
            this.node = node;
        }

        void update(boolean shown) {
            boolean symbol = shown && !decode(Native.icon(node)).isEmpty();
            if (shown) {
                String tint = forma.prop(node, "-exact-tint-color");
                if (!tint.isEmpty()) setImageTintList(ColorStateList.valueOf(forma.color(node, tint)));
                else if (symbol) setImageTintList(ColorStateList.valueOf(forma.foregroundColor(node)));
                else setImageTintList(null);
                if (symbol) setScaleType(ScaleType.FIT_CENTER);
                else switch (forma.prop(node, "object-fit")) {
                    case "cover": setScaleType(ScaleType.CENTER_CROP); break;
                    case "contain": setScaleType(ScaleType.FIT_CENTER); break;
                    case "none": setScaleType(ScaleType.CENTER); break;
                    case "scale-down": setScaleType(ScaleType.CENTER_INSIDE); break;
                    default: setScaleType(ScaleType.FIT_XY); break;
                }
            }
            String key = shown ? decode(Native.text(node)) : "";
            if (key.equals(address)) return;
            address = key;
            generation++;
            if (pending != null) {
                pending.waiting.remove(this);
                if (pending.waiting.isEmpty()) {
                    active.remove(pending.key);
                    pending.cancel();
                    workers.purge();
                }
                pending = null;
            }
            setImageDrawable(null);
            if (key.isEmpty()) return;
            if (symbol && key.startsWith("symbol:")) {
                byte[] glyph = Native.asset(node);
                if (glyph == null || glyph.length < 2) return;
                Path path = new Path();
                Svg.pathData(path, new String(glyph, 1, glyph.length - 1, StandardCharsets.UTF_8));
                if (glyph[0] != 0) path.setFillType(Path.FillType.EVEN_ODD);
                ShapeDrawable shape = new ShapeDrawable(new PathShape(path, 24, 24));
                shape.setIntrinsicWidth(24);
                shape.setIntrinsicHeight(24);
                Paint paint = shape.getPaint();
                if (glyph[0] == 0) {
                    paint.setStyle(Paint.Style.STROKE);
                    paint.setStrokeWidth(2);
                    paint.setStrokeCap(Paint.Cap.ROUND);
                    paint.setStrokeJoin(Paint.Join.ROUND);
                }
                setImageDrawable(shape);
                return;
            }
            Bitmap cached = decoded.get(key);
            if (cached != null) {
                complete(cached);
                return;
            }
            pending = active.get(key);
            if (pending == null) {
                pending = new Read(key, Native.asset(node));
                active.put(key, pending);
                pending.future = workers.submit(pending);
            }
            pending.waiting.add(this);
        }

        void complete(Bitmap data) {
            if (data != null) {
                setImageBitmap(data);
                // Match the Android canvas paint when scaling across a colour edge.
                var paint = ((BitmapDrawable)getDrawable()).getPaint();
                paint.setDither(false);
                paint.setAntiAlias(true);
                paint.setFilterBitmap(true);
            }
            int event = data == null ? ERROR : LOAD;
            if ((Native.eventMask(node) & event) == 0) return;
            int current = generation;
            main.post(() -> {
                if (destroyed || current != generation || Native.visible(node) == 0) return;
                Native.clock();
                // core-engine/src/input.rs delivers a fixed image error payload.
                String payload = event == ERROR ? "error" : "";
                if (Native.event(node, event, payload.getBytes(StandardCharsets.UTF_8)) != 0) refresh.run();
            });
        }
    }
}

package dev.exact.c23;

import android.graphics.*;
import android.os.Build;
import android.view.View;
import android.view.ViewGroup;
import android.widget.ImageView;
import java.io.ByteArrayOutputStream;

import static dev.exact.c23.Native.decode;

// Android implementations of the surfaces in apps/canvas-gallery/fixtures.ts
// and app.ts. Each visible canvas owns a transparent bitmap and persistent
// drawing context. Its CSS background stays a separate Android drawable.
final class CanvasGallery {
    private static final int INK = 0xff0f172a, RED = 0xffef4444, BLUE = 0xff2563eb,
            GREEN = 0xff16a34a, PURPLE = 0xff7c3aed, ORANGE = 0xfff97316,
            SKY = 0xff0ea5e9, PINK = 0xffe11d48, AMBER = 0xfff59e0b,
            DARK = 0xff1e293b, LIGHT = 0xffe2e8f0, SCARLET = 0xffdc2626;
    private final Main main;
    private final Forma forma;
    private final Tour fonts;
    private final View[] views;
    private final float density;
    private Bitmap image;
    private String path = "";
    byte[] encoded;

    CanvasGallery(Main main, Forma forma, Tour fonts, View[] views) {
        this.main = main;
        this.forma = forma;
        this.fonts = fonts;
        this.views = views;
        density = main.getResources().getDisplayMetrics().density;
    }

    View create(int i) {
        if (Native.parent(i) == 0 && Native.kind(i) == Native.ROW && !forma.has(i, "flex-wrap")) {
            Shared.Tray bar = new Shared.Tray(main);
            bar.setFillViewport(true);
            return bar;
        }
        switch (decode(Native.tag(i))) {
            case "canvas": return new Tile(i);
            case "image": return new Preview();
            default: return null;
        }
    }

    private final class Preview extends ImageView {
        byte[] showing;
        Preview() {
            super(main);
            setScaleType(ScaleType.FIT_XY);
        }
    }

    void update(int i, View view) {
        if (!(view instanceof Tile) && !(view instanceof Preview)) return;
        ViewGroup.LayoutParams lp = view.getLayoutParams();
        int width = Math.max(1, Math.round(Native.width(i) * density));
        int height = Math.max(1, Math.round(Native.height(i) * density));
        if (width != lp.width || height != lp.height) {
            lp.width = width;
            lp.height = height;
            view.setLayoutParams(lp);
        }
        if (view instanceof Tile) ((Tile)view).drawStep(width, height);
        else {
            Preview file = (Preview)view;
            byte[] bytes = path.equals(decode(Native.text(i))) ? encoded : null;
            if (bytes == file.showing) return;
            file.showing = bytes;
            file.setImageBitmap(bytes == null ? null : BitmapFactory.decodeByteArray(bytes, 0, bytes.length));
        }
    }

    // Capture the post-action bitmap after handling width and step changes.
    // The app only reads back its most recent answer. Keep that encoded file
    // in memory and let C enforce the app:/tmp grant and ticket identity.
    void capture() {
        int token = Native.captureToken();
        if (token <= 0) return;
        int node = Native.captureNode();
        String name = decode(Native.capturePath());
        Tile tile = node >= 0 && node < views.length && views[node] instanceof Tile ? (Tile)views[node] : null;
        Bitmap bitmap = tile != null && tile.getVisibility() == View.VISIBLE ? tile.bitmap : null;
        int width = 0, height = 0;
        if (bitmap != null && name.startsWith("app:/tmp/")) {
            ByteArrayOutputStream out = new ByteArrayOutputStream();
            Bitmap.CompressFormat format = name.endsWith(".jpg")
                    ? Bitmap.CompressFormat.JPEG : Bitmap.CompressFormat.PNG;
            if (bitmap.compress(format, 92, out) && out.size() != 0) {
                path = name;
                encoded = out.toByteArray();
                width = bitmap.getWidth();
                height = bitmap.getHeight();
            }
        }
        if (Native.captureDone(token, width, height, tile == null ? 1 : tile.scale) != 0)
            main.refreshRows();
    }

    final class Tile extends View {
        final int node;
        final String surface;
        final Paint filter = new Paint(Paint.FILTER_BITMAP_FLAG);
        Bitmap bitmap;
        Canvas ctx;
        float scale;
        int last = -1;

        Tile(int i) {
            super(main);
            node = i;
            surface = forma.prop(i, "surface");
            if (image == null) {
                byte[] bytes = Native.asset(i);
                if (bytes != null) image = BitmapFactory.decodeByteArray(bytes, 0, bytes.length);
            }
        }

        void reset() {
            bitmap = null;
            ctx = null;
            last = -1;
        }

        void drawStep(int width, int height) {
            int bw = (int)Forma.number(forma.prop(node, "bitmap-width"));
            int bh = (int)Forma.number(forma.prop(node, "bitmap-height"));
            scale = bw > 0 && bh > 0 ? 1 : density;
            if (bw <= 0 || bh <= 0) {
                bw = width;
                bh = height;
            }
            int step = (int)Forma.number(forma.prop(node, "step"));
            if (bitmap == null || bw != bitmap.getWidth() || bh != bitmap.getHeight()) {
                reset();
                if (bw > 16384 || bh > 16384 || (long)bw * bh > 4194304) return;
                bitmap = Bitmap.createBitmap(bw, bh, Bitmap.Config.ARGB_8888);
                ctx = new Canvas(bitmap);
                ctx.scale(scale, scale);
            }
            if (last == step) return;
            drawSurface(ctx, surface, step, this);
            last = step;
            invalidate();
        }

        @Override protected void onDraw(Canvas c) {
            if (bitmap != null) c.drawBitmap(bitmap, null, new Rect(0, 0, getWidth(), getHeight()), filter);
        }
    }

    private static Paint fill(int color) {
        Paint p = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
        p.setColor(color);
        return p;
    }

    private static Paint stroke(int color, float width) {
        Paint p = fill(color);
        p.setStyle(Paint.Style.STROKE);
        p.setStrokeWidth(width);
        p.setStrokeMiter(10);
        return p;
    }

    private static Paint shaded(Shader shader) {
        Paint p = fill(Color.BLACK);
        p.setShader(shader);
        return p;
    }

    private static void clear(Canvas c, float x, float y, float w, float h) {
        Paint p = fill(Color.TRANSPARENT);
        p.setBlendMode(BlendMode.CLEAR);
        c.drawRect(x, y, x + w, y + h, p);
    }

    private static Path lines(float... points) {
        Path path = new Path();
        path.moveTo(points[0], points[1]);
        for (int i = 2; i < points.length; i += 2) path.lineTo(points[i], points[i + 1]);
        return path;
    }

    private static Path star(float x, float y, float radius, boolean hole) {
        Path path = new Path();
        if (hole) path.setFillType(Path.FillType.EVEN_ODD);
        path.moveTo(x, y - radius);
        for (int i = 1; i < 5; i++) {
            double a = -Math.PI / 2 + i * 4 * Math.PI / 5;
            path.lineTo(x + radius * (float)Math.cos(a), y + radius * (float)Math.sin(a));
        }
        path.close();
        return path;
    }

    private static void round(Canvas c, float x, float y, float width, float height, Paint p, float... radii) {
        Path path = new Path();
        path.addRoundRect(new RectF(x, y, x + width, y + height), radii, Path.Direction.CW);
        c.drawPath(path, p);
    }

    private static int hsl(float hue, float saturation, float light) {
        float value = light + saturation * Math.min(light, 1 - light);
        return Color.HSVToColor(new float[]{hue % 360, value == 0 ? 0 : 2 * (1 - light / value), value});
    }

    private void drawSurface(Canvas c, String name, int step, Tile tile) {
        float width = tile.bitmap.getWidth() / tile.scale, height = tile.bitmap.getHeight() / tile.scale;
        Paint p;
        Path path;
        Matrix matrix;
        switch (name) {
            case "arc":
                c.drawArc(12, 22, 68, 78, 0, 180, false, fill(RED));
                c.drawArc(82, 22, 138, 78, 0, -180, false, fill(BLUE));
                p = stroke(INK, 3);
                c.drawArc(35, 10, 115, 90, -90, 90, false, p);
                c.drawCircle(75, 50, 12, p);
                c.drawArc(63, 73, 87, 97, 180, 90, true, fill(GREEN));
                break;
            case "caps":
                p = stroke(INK, 10);
                Paint.Cap[] caps = {Paint.Cap.BUTT, Paint.Cap.ROUND, Paint.Cap.SQUARE};
                Paint.Join[] joins = {Paint.Join.MITER, Paint.Join.ROUND, Paint.Join.BEVEL};
                for (int i = 0; i < 3; i++) {
                    p.setStrokeCap(caps[i]);
                    c.drawLine(15, 15 + i * 18, 60, 15 + i * 18, p);
                    Paint join = stroke(PURPLE, 8);
                    join.setStrokeJoin(joins[i]);
                    int x = i * 22;
                    c.drawPath(lines(80 + x, 85, 90 + x, 20, 100 + x, 85), join);
                }
                p = stroke(ORANGE, 6);
                p.setStrokeMiter(1.5f);
                c.drawPath(lines(10, 90, 30, 70, 50, 90), p);
                break;
            case "dash":
                p = stroke(INK, 3);
                for (int i = 0; i < 3; i++) {
                    p.setPathEffect(new DashPathEffect(i == 0 ? new float[]{10, 5}
                            : new float[]{8, 4, 2, 8, 4, 2}, i == 2 ? 6 : 0));
                    c.drawLine(10, 15 + i * 20, 140, 15 + i * 20, p);
                }
                p = stroke(SCARLET, 4);
                p.setPathEffect(new DashPathEffect(new float[]{12, 6}, 0));
                path = new Path();
                path.addCircle(75, 78, 16, Path.Direction.CW);
                c.drawPath(path, p);
                p.setPathEffect(null);
                c.drawRect(110, 65, 140, 90, p);
                break;
            case "arcto":
                path = lines(10, 90);
                path.arcTo(10, 10, 50, 50, 180, 90, false);
                path.arcTo(10, 10, 70, 70, 270, 90, false);
                path.lineTo(70, 90);
                c.drawPath(path, stroke(INK, 3));
                c.drawPath(lines(85, 20, 110, 20, 140, 45), stroke(BLUE, 3));
                c.drawPath(lines(85, 60, 140, 60, 140, 90), stroke(BLUE, 3));
                break;
            case "roundrect":
                c.drawRoundRect(8, 8, 68, 46, 10, 10, fill(SKY));
                round(c, 80, 8, 62, 38, fill(0xffa855f7), 2, 2, 10, 10, 18, 18, 26, 26);
                c.drawRoundRect(8, 54, 68, 92, 20, 8, fill(AMBER));
                round(c, 80, 54, 62, 38, stroke(INK, 3), 16, 16, 4, 4, 16, 16, 4, 4);
                c.drawCircle(110, 72, 10, fill(RED));
                break;
            case "ellipse":
                c.save();
                c.rotate((float)Math.toDegrees(.5), 40, 50);
                c.drawOval(10, 34, 70, 66, fill(GREEN));
                c.drawArc(10, 34, 70, 66, 0, -180, false, stroke(INK, 2));
                c.restore();
                c.drawPath(star(110, 52, 32, true), fill(PINK));
                break;
            case "transform":
                c.save();
                c.translate(30, 30);
                c.rotate((float)Math.toDegrees(.4));
                c.drawRect(-15, -10, 15, 10, fill(SKY));
                c.restore();
                c.save();
                c.translate(75, 50);
                c.scale(3, 1);
                c.drawCircle(0, 0, 10, stroke(SCARLET, 2));
                c.restore();
                c.save();
                matrix = new Matrix();
                matrix.setValues(new float[]{1, -.4f, 110, .3f, 1, 60, 0, 0, 1});
                c.concat(matrix);
                c.drawRect(0, 0, 25, 25, fill(0xff84cc16));
                c.restore();
                c.drawRect(10, 70, 50, 90, stroke(PURPLE, 4));
                c.drawRect(140, 5, 145, 10, fill(INK));
                break;
            case "kept":
                path = lines(20, 80, 60, 15, 100, 80);
                path.close();
                c.drawPath(path, fill(0xfffde047));
                clear(c, 50, 50, 20, 20);
                c.drawPath(path, stroke(INK, 4));
                path.addRect(110, 20, 140, 80, Path.Direction.CW);
                c.drawPath(path, fill(0x802563eb));
                break;
            case "linear":
                c.drawRect(10, 10, 140, 45, shaded(new LinearGradient(10, 0, 140, 0, RED, BLUE, Shader.TileMode.CLAMP)));
                c.drawRect(10, 55, 140, 90, shaded(new LinearGradient(10, 0, 140, 0,
                        new int[]{RED, 0xfffacc15, BLUE}, null, Shader.TileMode.CLAMP)));
                break;
            case "radial":
                Shader a = new RadialGradient(40, 50, 36,
                        new int[]{Color.WHITE, Color.WHITE, hsl(160, .8f, .4f), Color.TRANSPARENT},
                        new float[]{0, 4f / 36, 23.2f / 36, 1}, Shader.TileMode.CLAMP);
                c.drawRect(0, 0, 80, 100, shaded(a));
                Shader b = Build.VERSION.SDK_INT >= 31 ? new RadialGradient(100, 40, 5, 115, 55, 30,
                        new long[]{Color.pack(ORANGE), Color.pack(0xff7c2d12)}, null, Shader.TileMode.CLAMP)
                        : new RadialGradient(110, 50, 30, ORANGE, 0xff7c2d12, Shader.TileMode.CLAMP);
                c.drawCircle(115, 55, 30, shaded(b));
                p = stroke(INK, 6);
                p.setShader(a);
                c.drawRect(85, 8, 140, 20, p);
                break;
            case "alpha":
                c.drawRect(15, 15, 75, 65, fill(0x99ef4444));
                c.drawRect(45, 35, 105, 85, fill(0x992563eb));
                c.drawCircle(110, 40, 26, fill(0x8016a34a));
                c.drawRect(10, 70, 140, 90, stroke(0x400f172a, 8));
                break;
            case "composite":
                blend(c);
                break;
            case "clip":
                c.save();
                c.clipPath(star(38, 52, 34, false));
                c.drawRect(0, 0, 75, 100, fill(SKY));
                c.restore();
                c.save();
                c.clipPath(star(112, 52, 34, true));
                c.drawRect(75, 0, 150, 100, fill(0xfff43f5e));
                c.restore();
                c.drawRect(70, 45, 80, 55, fill(INK));
                break;
            case "clear":
                c.drawRect(0, 0, 150, 100, fill(DARK));
                c.save();
                c.translate(45, 50);
                c.rotate((float)Math.toDegrees(.5));
                clear(c, -20, -12, 40, 24);
                c.restore();
                c.save();
                path = new Path();
                path.addCircle(110, 50, 25, Path.Direction.CW);
                c.clipPath(path);
                clear(c, 90, 20, 60, 30);
                c.restore();
                break;
            case "bitmap":
                c.drawColor(LIGHT);
                for (int y = 0; y < 5; y++) for (int x = 0; x < 8; x++)
                    if ((x + y) % 2 != 0) c.drawRect(x * 5, y * 5, x * 5 + 5, y * 5 + 5, fill(INK));
                c.drawLine(0, 25, 40, 0, stroke(SCARLET, 1));
                break;
            case "accumulate":
                c.drawCircle(20 + step * 28, 50, 11, fill(hsl(step * 60, .7f, .45f)));
                break;
            case "stack":
                if (step == 0) {
                    c.save();
                    c.translate(40, 0);
                }
                c.drawRect(10 + step * 12, 20 + step * 18, 40 + step * 12, 34 + step * 18,
                        fill(c.getSaveCount() > 1 ? RED : Color.BLACK));
                if (step == 1 && c.getSaveCount() > 1) c.restore();
                break;
            case "reset":
                if (step == 0) {
                    c.drawColor(GREEN);
                    c.save();
                    c.clipRect(0, 0, 75, 100);
                } else if (step == 1) clear(c, 0, 0, width, height);
                else if (step == 2) {
                    c.restoreToCount(1);
                    c.drawColor(Color.TRANSPARENT, PorterDuff.Mode.CLEAR);
                    c.drawRect(20, 20, 130, 80, fill(BLUE));
                } else if (step == 3) clear(c, 0, 0, 60, 60);
                break;
            case "throws":
                c.drawRect(10 + step * 20, 10, 28 + step * 20, 28, fill(AMBER));
                if (step % 2 == 1) {
                    c.drawRect(10 + step * 20, 40, 28 + step * 20, 58, fill(INK));
                    break; // The fixture's invalid radius stops this frame here.
                }
                c.drawRect(10 + step * 20, 70, 28 + step * 20, 88, fill(SCARLET));
                break;
            case "resize":
                c.drawRect(4, 4, width - 4, 18, fill(step == 0 ? PURPLE : Color.BLACK));
                c.drawRect(.5f, .5f, width - .5f, height - .5f, stroke(Color.BLACK, 1));
                break;
            case "annotate":
                if (tile.last < 0) {
                    drawImage(c, 0, 0, 150, 100, fill(Color.BLACK));
                    c.drawText("Exact", 10, 28, font(18, 700, false, INK));
                }
                p = stroke(hsl(step * 70, .8f, .4f), 4);
                p.setStrokeCap(Paint.Cap.ROUND);
                c.drawLine(12 + step % 4 * 30, 85, 32 + step % 4 * 30, 50, p);
                c.drawRect(0, 92, 150, 100, fill(step % 2 == 1 ? RED : BLUE));
                break;
            case "blank": break;
            case "captureOrder": c.drawColor(step % 2 == 1 ? Color.BLUE : Color.RED); break;
            case "textalign": case "baseline": case "textstyle": case "textmeasure": case "textrtl":
                textSurface(c, name, tile.node);
                break;
            default: pictures(c, name, tile);
        }
    }

    private static void blend(Canvas c) {
        BlendMode[] ops = {BlendMode.SRC_OVER, BlendMode.SRC_ATOP, BlendMode.DST_OVER, BlendMode.DST_OUT,
                BlendMode.XOR, BlendMode.PLUS, BlendMode.MULTIPLY, BlendMode.SCREEN, BlendMode.OVERLAY,
                BlendMode.DARKEN, BlendMode.LIGHTEN, BlendMode.COLOR_DODGE, BlendMode.COLOR_BURN,
                BlendMode.HARD_LIGHT, BlendMode.SOFT_LIGHT, BlendMode.DIFFERENCE, BlendMode.EXCLUSION,
                BlendMode.HUE, BlendMode.SATURATION, BlendMode.COLOR, BlendMode.LUMINOSITY};
        for (int i = 0; i < ops.length; i++) {
            int x = i % 7 * 21 + 2, y = i / 7 * 33 + 2;
            c.save();
            c.clipRect(x, y, x + 20, y + 32);
            c.drawRect(x, y, x + 14, y + 22, fill(0xb32563eb));
            Paint p = fill(0xccef4444);
            p.setBlendMode(ops[i]);
            c.drawCircle(x + 13, y + 20, 9, p);
            c.restore();
        }
    }

    private Paint font(float size, int weight, boolean italic, int color) {
        Paint p = fill(color);
        if (fonts != null) p.setTypeface(fonts.face("Exposure Sans", weight, italic));
        p.setTextSize(size);
        p.setSubpixelText(true);
        return p;
    }

    private void measured(Canvas c, String text, float x, float y, Paint p) {
        Rect box = new Rect();
        p.getTextBounds(text, 0, text.length(), box);
        c.drawRect(x + box.left, y + box.top, x + box.right, y + box.bottom, stroke(RED, 1));
        c.drawRect(x + box.left, y + box.bottom + 2, x + box.left + p.measureText(text),
                y + box.bottom + 4, p);
        c.drawText(text, x, y, p);
    }

    private void textSurface(Canvas c, String name, int node) {
        Paint p;
        switch (name) {
            case "textalign":
                c.drawLine(75.5f, 0, 75.5f, 100, stroke(0xff94a3b8, 1));
                p = font(15, 400, false, INK);
                String[] words = {"start", "end", "left", "right", "center"};
                for (int i = 0; i < words.length; i++) {
                    p.setTextAlign(i == 4 ? Paint.Align.CENTER : i % 2 == 0 ? Paint.Align.LEFT : Paint.Align.RIGHT);
                    c.drawText(words[i], 75, 16 + i * 19, p);
                }
                break;
            case "baseline":
                c.drawLine(0, 50.5f, 150, 50.5f, stroke(RED, 1));
                p = font(18, 700, false, DARK);
                Paint.FontMetrics metrics = p.getFontMetrics();
                float[] offsets = {metrics.ascent, .8f * metrics.ascent,
                        (metrics.ascent + metrics.descent) / 2, 0, metrics.descent, metrics.descent};
                for (int i = 0; i < offsets.length; i++) c.drawText("Ág", 2 + i * 25, 50 - offsets[i], p);
                break;
            case "textstyle":
                c.drawText("Italic", 6, 20, font(16, 400, true, PURPLE));
                p = font(22, 700, false, INK);
                p.setStyle(Paint.Style.STROKE);
                p.setStrokeWidth(1);
                c.drawText("Stroke", 70, 22, p);
                p = font(24, 700, false, INK);
                p.setShader(new LinearGradient(6, 0, 140, 0, RED, BLUE, Shader.TileMode.CLAMP));
                c.drawText("Gradient", 6, 52, p);
                p = font(16, 400, false, GREEN);
                String squeezed = "Squeezed into sixty";
                p.setTextScaleX(Math.min(1, 60 / p.measureText(squeezed)));
                c.drawText(squeezed, 6, 74, p);
                p.setTextScaleX(1);
                p.setLetterSpacing(3 / 16f);
                p.setColor(INK);
                c.drawText("spaced", 72, 74, p);
                c.save();
                c.translate(20, 92);
                c.rotate((float)Math.toDegrees(-.12));
                c.drawText("rotated 12°", 0, 0, font(16, 400, false, 0xffb45309));
                c.restore();
                break;
            case "textmeasure":
                measured(c, "Measure", 8, 36, font(26, 400, false, INK));
                p = font(20, 700, false, INK);
                measured(c, "jumpy", 75 - p.measureText("jumpy") * .5f, 60 - p.ascent(), p);
                break;
            case "textrtl":
                p = font(16, 400, false, INK);
                p.setTextAlign(Paint.Align.RIGHT);
                c.drawText("Hello, world!", 144, 22, p);
                p.setTextAlign(Paint.Align.LEFT);
                c.drawText("(end) 42", 144, 46, p);
                p.setColor(BLUE);
                c.drawText("Hello, world!", 6, 72, p);
                p.setColor(forma.color(node, "currentColor"));
                c.drawText("current colour", 6, 94, p);
                break;
        }
    }

    private void drawImage(Canvas c, float x, float y, float width, float height, Paint p) {
        if (image != null) c.drawBitmap(image, null, new RectF(x, y, x + width, y + height), p);
    }

    private static Shader wheel(float x, float y, float degrees, int... colors) {
        Shader gradient = new SweepGradient(x, y, colors, null);
        Matrix rotation = new Matrix();
        rotation.setRotate(degrees, x, y);
        gradient.setLocalMatrix(rotation);
        return gradient;
    }

    private void pictures(Canvas c, String name, Tile tile) {
        Paint p = fill(Color.BLACK);
        switch (name) {
            case "image":
                if (image == null) return;
                drawImage(c, 4, 4, 40, 30, p);
                drawImage(c, 50, 4, 60, 45, p);
                c.drawBitmap(image, new Rect(20, 15, 40, 30), new RectF(114, 4, 146, 28), p);
                p.setFilterBitmap(false);
                drawImage(c, 4, 52, 80, 45, p);
                p.setFilterBitmap(true);
                p.setAlpha(128);
                c.drawBitmap(image, new Rect(0, 0, 30, 20), new RectF(104, 69, 146, 97), p);
                break;
            case "pattern":
                if (image == null) return;
                Shader repeat = new BitmapShader(image, Shader.TileMode.REPEAT, Shader.TileMode.REPEAT);
                c.drawRect(0, 0, 70, 100, shaded(repeat));
                Matrix m = new Matrix();
                m.setScale(.5f, .5f);
                m.postTranslate(75, 10);
                repeat.setLocalMatrix(m);
                c.drawRect(75, 10, 150, 25, shaded(repeat));
                // The no-repeat pattern is at (0,0). Its 40x30 source
                // and the stroke at (84,66) have no intersection.
                break;
            case "conic":
                c.drawCircle(40, 50, 36, shaded(wheel(40, 50, -90, RED, AMBER, GREEN, BLUE, RED)));
                c.drawRect(80, 20, 140, 80, shaded(wheel(110, 50, (float)Math.toDegrees(.8), INK, LIGHT, INK)));
                break;
            case "path2d":
                Path heart = lines(30, 25);
                heart.arcTo(30, 15, 50, 35, 180, 180, false);
                heart.arcTo(50, 15, 70, 35, 180, 180, false);
                heart.quadTo(70, 45, 50, 60);
                heart.quadTo(30, 45, 30, 25);
                heart.close();
                c.drawPath(heart, fill(PINK));
                Path ring = new Path();
                ring.setFillType(Path.FillType.EVEN_ODD);
                ring.addCircle(110, 50, 30, Path.Direction.CW);
                ring.addCircle(110, 50, 15, Path.Direction.CCW);
                c.drawPath(ring, fill(SKY));
                Path both = new Path();
                Matrix transform = new Matrix();
                transform.setScale(.6f, .6f);
                transform.postTranslate(-10, 55);
                both.addPath(heart, transform);
                c.drawPath(both, stroke(INK, 2));
                c.save();
                c.clipPath(ring);
                c.drawRect(80, 40, 150, 60, fill(0xccfacc15));
                c.restore();
                c.drawPath(heart, fill(PINK));
                c.drawRect(2, 2, 12, 12, fill(GREEN));
                break;
            case "shadow":
                p = fill(0xff38bdf8);
                p.setShadowLayer(6, 4, 5, 0x990f172a);
                c.drawRect(10, 10, 60, 44, p);
                p = stroke(ORANGE, 6);
                p.setShadowLayer(6, 4, 5, 0x990f172a);
                c.drawCircle(100, 30, 18, p);
                c.drawText("Shadow", 13, 77, font(20, 700, false, SCARLET));
                c.drawText("Shadow", 10, 80, font(20, 700, false, INK));
                p = fill(Color.BLACK);
                p.setShadowLayer(3, 3, -3, SCARLET);
                drawImage(c, 100, 62, 40, 30, p);
                break;
            case "extent":
                BlendMode[] ops = {BlendMode.SRC_IN, BlendMode.SRC_OUT, BlendMode.DST_IN,
                        BlendMode.DST_ATOP, BlendMode.SRC};
                for (int i = 0; i < ops.length; i++) {
                    int x = i * 30 + 1;
                    c.save();
                    c.clipRect(x, 2, x + 28, 62);
                    c.drawRect(x, 2, x + 20, 42, fill(0xcc2563eb));
                    p.setBlendMode(ops[i]);
                    // A transparent layer extends the source to the clip.
                    c.saveLayer(x, 2, x + 28, 62, p);
                    c.drawCircle(x + 17, 34, 11, fill(0xb3ef4444));
                    c.restore();
                    c.restore();
                }
                c.save();
                c.clipRect(4, 66, 146, 96);
                c.drawColor(GREEN);
                c.drawColor(Color.TRANSPARENT, PorterDuff.Mode.CLEAR);
                drawImage(c, 60, 70, 30, 22, fill(0x99000000));
                c.restore();
                break;
            case "pixels":
                c.drawColor(LIGHT);
                pixels(tile.bitmap, tile.scale);
                int lab = Color.valueOf(50, 40, 59.5f, 1, ColorSpace.get(ColorSpace.Named.CIE_LAB)).toArgb();
                int p3 = Color.valueOf(.2f, .6f, .3f, 1, ColorSpace.get(ColorSpace.Named.DISPLAY_P3)).toArgb();
                c.drawRect(100, 8, 140, 28, fill(lab));
                c.drawRect(100, 34, 140, 54, fill(0xcc40b1b7)); // OKLCH(0.7 0.1 200 / 0.8) in sRGB
                c.drawRect(100, 60, 140, 80, fill(p3));
                break;
            default: throw new IllegalArgumentException("Unknown canvas surface " + name);
        }
    }

    private static void pixels(Bitmap bitmap, float scale) {
        int w = Math.round(40 * scale), h = Math.round(30 * scale);
        int[] data = new int[w * h];
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++)
            data[y * w + x] = Color.argb(x < w * .5f ? 255 : 128,
                    Math.round(x * 255f / w), Math.round(y * 255f / h), 160);
        int left = Math.round(10 * scale), top = Math.round(5 * scale);
        bitmap.setPixels(data, 0, w, left, left, w, h);
        bitmap.setPixels(data, top * w + left, w, Math.round(40 * scale) + left,
                Math.round(50 * scale) + top, w - left, Math.min(h - top, Math.round(18 * scale)));
    }
}

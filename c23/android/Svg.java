package dev.exact.c23;

import android.content.Context;
import android.graphics.*;
import android.view.MotionEvent;
import android.view.View;
import android.widget.LinearLayout;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.Locale;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

import static dev.exact.c23.Forma.number;
import static dev.exact.c23.Native.decode;

// One Android view per SVG viewport. Its shapes, defs and paint servers
// stay in document order. Complex graphics use a bitmap for hit testing
// and to bound the memory used by filter regions.
@SuppressWarnings("deprecation") // Canvas matrices below belong to our own bitmap canvases.
final class Svg extends View {
    static final class Node {
        final int index;
        final String tag;
        final boolean press;
        final ArrayList<Node> children = new ArrayList<>();
        final HashMap<String, String> attrs = new HashMap<>();
        String text;

        Node(int i) {
            index = i;
            tag = decode(Native.tag(i));
            press = Native.pressable(i) != 0;
        }

        String get(String key) { return attrs.getOrDefault(key, ""); }
        String get(String key, String fallback) { return attrs.getOrDefault(key, fallback); }
        float num(String key, float fallback) { return attrs.containsKey(key) ? number(get(key)) : fallback; }

        void read(Forma forma) {
            attrs.clear();
            int n = Native.styleCount(index);
            for (int i = 0; i < n; i++)
                attrs.put(decode(Native.styleKey(index, i)), decode(Native.styleValue(index, i)));
            String color = decode(Native.color(index));
            if (!color.isEmpty()) attrs.put("color", color);
            for (String key : new String[]{"stroke", "fill", "color"})
                if (attrs.containsKey(key)) attrs.put(key, forma.svgPaint(index, attrs.get(key)));
            if (Native.fontSize(index) > 0) attrs.put("font-size", Integer.toString(Native.fontSize(index)));
            if (tag.equals("text") || tag.equals("tspan")) text = decode(Native.text(index));
            if (!get("animation").isEmpty()) animate(this);
        }
    }

    static final class Scene {
        final Node[] tree;
        final HashMap<String, Node> names = new HashMap<>();

        Scene(int count) { tree = new Node[count]; }

        boolean owns(int node) { return tree[node] != null; }

        Svg create(Context context, int root, Runnable refresh) {
            if (Native.svg(root) == 0 || !decode(Native.tag(root)).equals("svg")) return null;
            // The live charts use individual animated children. Keep that
            // path for simple viewports with only circles and polylines.
            int end = root + 1;
            boolean complex = false;
            while (end < tree.length && Native.parent(end) >= root) {
                String tag = decode(Native.tag(end));
                complex |= !tag.equals("circle") && !tag.equals("polyline") || Native.pressable(end) != 0;
                end++;
            }
            if (!complex) return null;
            boolean interactive = false;
            Svg svg = new Svg(context, this, root, end, refresh);
            for (int i = root; i < end; i++) {
                Node node = new Node(i);
                tree[i] = node;
                if (i != root) tree[Native.parent(i)].children.add(node);
                String id = decode(Native.domId(i));
                if (!id.isEmpty()) {
                    svg.local.put(id, node);
                    names.putIfAbsent(id, node);
                }
                interactive |= node.press;
            }
            svg.setClickable(interactive);
            svg.setFocusable(interactive);
            return svg;
        }
    }

    private static final Pattern NUM = Pattern.compile("[-+]?(?:[0-9]*\\.)?[0-9]+(?:[eE][-+]?[0-9]+)?");
    private static final Pattern CALL = Pattern.compile("([a-zA-Z-]+)\\(([^)]+)\\)");
    private final Scene scene;
    private final int root, end;
    private final Runnable refresh;
    private final HashMap<String, Node> local = new HashMap<>();
    private final ArrayList<Hit> hits = new ArrayList<>();
    private final float density;
    private Bitmap bitmap;
    private float viewportWidth, viewportHeight;
    private int down = -1;
    private boolean dirty = true;

    private Svg(Context context, Scene scene, int root, int end, Runnable refresh) {
        super(context);
        this.scene = scene;
        this.root = root;
        this.end = end;
        this.refresh = refresh;
        density = getResources().getDisplayMetrics().density;
    }

    void update(Forma forma) {
        for (int i = root; i < end; i++) scene.tree[i].read(forma);
        Node n = scene.tree[root];
        if (!n.attrs.containsKey("color")) n.attrs.put("color", forma.svgInk(root));
        dirty = true;
        invalidate();
    }

    @Override protected void onMeasure(int ws, int hs) {
        int w = MeasureSpec.getSize(ws);
        float[] box = numbers(scene.tree[root].get("viewBox"));
        int h = box.length == 4 && box[2] > 0 ? Math.round(w * box[3] / box[2]) : 0;
        setMeasuredDimension(w, resolveSize(h, hs));
    }

    private boolean direct() {
        for (int i = root; i < end; i++) {
            Node n = scene.tree[i];
            // References can pull in filters or targets from another viewport.
            if (i != root) switch (n.tag) {
                case "g": case "path": case "circle": case "ellipse": case "rect":
                case "line": case "polyline": case "polygon": break;
                default: return false;
            }
            if (n.press || !n.get("filter").isEmpty() || !n.get("mask").isEmpty()
                    || !n.get("vector-effect").isEmpty() || !n.get("mix-blend-mode").isEmpty()
                    || n.get("stroke").startsWith("url(") || n.get("fill").startsWith("url(")) return false;
        }
        return true;
    }

    private void drawViewport(Canvas target) {
        hits.clear();
        viewportWidth = getWidth() / density;
        viewportHeight = getHeight() / density;
        target.scale(density, density);
        Node n = scene.tree[root];
        viewport(target, n, viewportWidth, viewportHeight);
        children(target, n, new Style(null, n), 0);
    }

    @Override protected void onDraw(Canvas canvas) {
        if (getWidth() <= 0 || getHeight() <= 0) return;
        // Match ExactVectorRenderer on a software canvas. Compositing
        // through an extra transparent bitmap rounds antialiased edges.
        if (!canvas.isHardwareAccelerated() && direct()) {
            int saved = canvas.save();
            canvas.clipRect(0, 0, getWidth(), getHeight());
            drawViewport(canvas);
            canvas.restoreToCount(saved);
            return;
        }
        if (bitmap == null || bitmap.getWidth() != getWidth() || bitmap.getHeight() != getHeight()) {
            bitmap = Bitmap.createBitmap(getWidth(), getHeight(), Bitmap.Config.ARGB_8888);
            dirty = true;
        }
        if (dirty) {
            bitmap.eraseColor(Color.TRANSPARENT);
            drawViewport(new Canvas(bitmap));
            dirty = false;
        }
        canvas.drawBitmap(bitmap, 0, 0, null);
    }

    @Override protected void onVisibilityChanged(View changed, int visibility) {
        super.onVisibilityChanged(changed, visibility);
        if (visibility != VISIBLE) bitmap = null;
    }

    private static final class Hit {
        final int node;
        final Region area = new Region();

        Hit(int node, Path path, Matrix matrix, int width, int height) {
            this.node = node;
            Path screen = new Path();
            path.transform(matrix, screen);
            area.setPath(screen, new Region(0, 0, width, height));
        }
    }

    private int hit(MotionEvent event) {
        if (dirty || bitmap == null) onDraw(new Canvas());
        for (int i = hits.size() - 1; i >= 0; i--) {
            Hit hit = hits.get(i);
            if (hit.area.contains((int) event.getX(), (int) event.getY())) return hit.node;
        }
        return -1;
    }

    @Override public boolean onTouchEvent(MotionEvent event) {
        if (!isClickable()) return false;
        int action = event.getActionMasked();
        if (action == MotionEvent.ACTION_DOWN) {
            down = hit(event);
            return down >= 0;
        }
        if (action == MotionEvent.ACTION_UP) {
            int target = down;
            down = -1;
            if (target >= 0 && target == hit(event)) {
                performClick();
                if (Native.press(target) != 0) refresh.run();
            }
        }
        if (action == MotionEvent.ACTION_CANCEL) down = -1;
        return true;
    }

    private static float[] numbers(String value) {
        Matcher m = NUM.matcher(value);
        ArrayList<Float> result = new ArrayList<>();
        while (m.find()) result.add(number(m.group()));
        float[] out = new float[result.size()];
        for (int i = 0; i < out.length; i++) out[i] = result.get(i);
        return out;
    }

    private static float length(String raw, float total) {
        if (raw.isEmpty()) return 0;
        if (raw.endsWith("%")) return number(raw.substring(0, raw.length() - 1)) * total / 100;
        if (raw.endsWith("in")) return number(raw.substring(0, raw.length() - 2)) * 96;
        if (raw.endsWith("pt")) return number(raw.substring(0, raw.length() - 2)) * 96 / 72;
        if (raw.endsWith("mm")) return number(raw.substring(0, raw.length() - 2)) * 96 / 25.4f;
        return number(raw);
    }

    private float x(Node n, String key) { return length(n.get(key), viewportWidth); }
    private float y(Node n, String key) { return length(n.get(key), viewportHeight); }

    static int color(String raw) {
        raw = raw.trim();
        if (raw.equals("none") || raw.isEmpty()) return Color.TRANSPARENT;
        if (raw.startsWith("rgba(")) {
            float[] c = numbers(raw);
            if (c.length == 4) return Color.argb(Math.round(c[3] * 255), (int) c[0], (int) c[1], (int) c[2]);
        }
        if (raw.startsWith("#") && raw.length() == 9) raw = "#" + raw.substring(7) + raw.substring(1, 7);
        // Android's names for green and gray have different RGB values from CSS.
        if (raw.equalsIgnoreCase("green")) return 0xff008000;
        if (raw.equalsIgnoreCase("gray") || raw.equalsIgnoreCase("grey")) return 0xff808080;
        try { return Color.parseColor(raw); }
        catch (IllegalArgumentException ignored) { return Color.TRANSPARENT; }
    }

    static int alpha(int argb, float a) {
        return argb & 0xffffff | Math.round(Color.alpha(argb) * Math.max(0, Math.min(1, a))) << 24;
    }

    private static String interpolate(String from, String to, float t) {
        if (from.startsWith("#") || from.startsWith("rgba(")) {
            int a = color(from), b = color(to);
            float p = Color.alpha(a) * (1 - t), q = Color.alpha(b) * t, total = Math.max(p + q, .001f);
            int r = Math.round((Color.red(a) * p + Color.red(b) * q) / total);
            int g = Math.round((Color.green(a) * p + Color.green(b) * q) / total);
            int blue = Math.round((Color.blue(a) * p + Color.blue(b) * q) / total);
            return String.format(Locale.ROOT, "#%02x%02x%02x%02x", r, g, blue, Math.round(total));
        }
        return Float.toString(number(from) * (1 - t) + number(to) * t);
    }

    private static void animate(Node n) {
        for (String item : n.get("animation").split(",\\s*")) {
            String[] args = item.trim().split("\\s+");
            if (args.length < 4) continue;
            int duration = Motion.millis(args[1]);
            if (duration <= 0) continue;
            float p = Math.min(1, Math.max(0, -Motion.millis(args[3]) / (float) duration));
            float t = Motion.easing(args[2]).getInterpolation(p);
            HashMap<String, String> start = new HashMap<>();
            for (int i = 0; i < Native.frameCount(); i++) {
                if (!decode(Native.frameName(i)).equals(args[0])) continue;
                String key = decode(Native.frameKey(i)), value = decode(Native.frameValue(i));
                if (Native.framePercent(i) == 0) start.put(key, value);
                else if (start.containsKey(key)) n.attrs.put(key, interpolate(start.get(key), value, t));
            }
        }
    }

    private static final class Style {
        final HashMap<String, String> values;
        final int target;

        Style(Style parent, Node n) {
            values = parent == null ? new HashMap<>() : new HashMap<>(parent.values);
            for (var prop : n.attrs.entrySet()) {
                String key = prop.getKey();
                if (key.startsWith("stroke") || key.startsWith("fill") || key.startsWith("font-") ||
                        key.equals("color") || key.equals("visibility") || key.equals("pointer-events") ||
                        key.equals("dominant-baseline") || key.equals("text-anchor"))
                    values.put(key, prop.getValue());
            }
            target = n.press ? n.index : parent == null ? -1 : parent.target;
        }

        String get(String key, String fallback) {
            String v = values.getOrDefault(key, fallback);
            return v.equalsIgnoreCase("currentcolor") ? values.getOrDefault("color", "#000000") : v;
        }
        float num(String key, float fallback) {
            return values.containsKey(key) ? number(values.get(key)) : fallback;
        }
    }

    Node reference(String raw) {
        int hash = raw.indexOf('#');
        if (hash < 0) return null;
        int end = raw.indexOf(')', hash);
        String id = raw.substring(hash + 1, end < 0 ? raw.length() : end);
        return local.getOrDefault(id, scene.names.get(id));
    }

    private void viewport(Canvas canvas, Node n, float w, float h) {
        float[] box = numbers(n.get("viewBox"));
        if (box.length != 4 || box[2] <= 0 || box[3] <= 0) {
            viewportWidth = w;
            viewportHeight = h;
            return;
        }
        float sx = w / box[2], sy = h / box[3];
        String align = n.get("preserveAspectRatio", "xMidYMid meet");
        if (!align.equals("none")) {
            sx = sy = align.contains("slice") ? Math.max(sx, sy) : Math.min(sx, sy);
            canvas.translate((w - sx * box[2]) * (align.contains("xMin") ? 0 : align.contains("xMax") ? 1 : .5f),
                    (h - sy * box[3]) * (align.contains("YMin") ? 0 : align.contains("YMax") ? 1 : .5f));
        }
        canvas.scale(sx, sy);
        canvas.translate(-box[0], -box[1]);
        viewportWidth = box[2];
        viewportHeight = box[3];
    }

    private static Matrix transform(String value) {
        Matrix matrix = new Matrix();
        Matcher calls = CALL.matcher(value);
        while (calls.find()) {
            float[] v = numbers(calls.group(2));
            if (v.length == 0) continue;
            switch (calls.group(1)) {
                case "translate": matrix.preTranslate(v[0], v.length > 1 ? v[1] : 0); break;
                case "rotate":
                    if (v.length >= 3) matrix.preRotate(v[0], v[1], v[2]);
                    else matrix.preRotate(v[0]);
                    break;
                case "scale": matrix.preScale(v[0], v.length > 1 ? v[1] : v[0]); break;
                case "skewX": matrix.preSkew((float) Math.tan(Math.toRadians(v[0])), 0); break;
                case "skewY": matrix.preSkew(0, (float) Math.tan(Math.toRadians(v[0]))); break;
                case "matrix":
                    if (v.length < 6) break;
                    Matrix raw = new Matrix();
                    raw.setValues(new float[]{v[0], v[2], v[4], v[1], v[3], v[5], 0, 0, 1});
                    matrix.preConcat(raw);
                    break;
            }
        }
        return matrix;
    }

    private static void transform(Canvas canvas, Node n, RectF box) {
        float x = 0, y = 0;
        if (n.get("transform-box").equals("fill-box")) {
            boolean centered = n.get("transform-origin").equals("center");
            x = centered ? box.centerX() : box.left;
            y = centered ? box.centerY() : box.top;
        }
        if (n.attrs.containsKey("translate")) {
            float[] pair = numbers(n.get("translate"));
            if (pair.length > 0) canvas.translate(pair[0], pair.length > 1 ? pair[1] : 0);
        }
        canvas.translate(x, y);
        canvas.rotate(n.num("rotate", 0));
        float scale = n.num("scale", 1);
        canvas.scale(scale, scale);
        if (n.attrs.containsKey("transform")) canvas.concat(transform(n.get("transform")));
        canvas.translate(-x, -y);
    }

    private Path geometry(Node n) {
        Path path = new Path();
        switch (n.tag) {
            case "rect":
                float x = x(n, "x"), y = y(n, "y"), w = x(n, "width"), h = y(n, "height");
                float rx = x(n, "rx"), ry = y(n, "ry");
                path.addRoundRect(x, y, x + w, y + h, rx > 0 ? rx : ry, ry > 0 ? ry : rx, Path.Direction.CW);
                break;
            case "circle":
                float radius = length(n.get("r"), (float) Math.hypot(viewportWidth, viewportHeight) / 1.41421356f);
                ellipse(path, x(n, "cx"), y(n, "cy"), radius, radius);
                break;
            case "ellipse":
                float cx = x(n, "cx"), cy = y(n, "cy"), a = x(n, "rx"), b = y(n, "ry");
                ellipse(path, cx, cy, a, b);
                break;
            case "line":
                path.moveTo(x(n, "x1"), y(n, "y1"));
                path.lineTo(x(n, "x2"), y(n, "y2"));
                break;
            case "polygon":
            case "polyline":
                float[] pts = numbers(n.get("points"));
                for (int i = 0; i + 1 < pts.length; i += 2) {
                    if (i == 0) path.moveTo(pts[i], pts[i + 1]);
                    else path.lineTo(pts[i], pts[i + 1]);
                }
                if (n.tag.equals("polygon")) path.close();
                break;
            case "path": pathData(path, n.get("d")); break;
            default: return null;
        }
        if (n.get("fill-rule").equals("evenodd") || n.get("clip-rule").equals("evenodd"))
            path.setFillType(Path.FillType.EVEN_ODD);
        return path;
    }

    // The baked Android vector records use four cubic segments per ellipse.
    private static void ellipse(Path path, float x, float y, float rx, float ry) {
        if (rx <= 0 || ry <= 0) return;
        float kx = rx * .5522848f, ky = ry * .5522848f;
        path.moveTo(x + rx, y);
        path.cubicTo(x + rx, y + ky, x + kx, y + ry, x, y + ry);
        path.cubicTo(x - kx, y + ry, x - rx, y + ky, x - rx, y);
        path.cubicTo(x - rx, y - ky, x - kx, y - ry, x, y - ry);
        path.cubicTo(x + kx, y - ry, x + rx, y - ky, x + rx, y);
        path.close();
    }

    // SVG endpoint-to-center conversion, as in svg-parse/src/path.rs.
    // Split the sweep into cubics of at most a quarter turn. Path.arcTo
    // uses conics and cannot express a rotated ellipse directly.
    private static void arc(Path path, double x, double y, float[] v, int i, float ex, float ey) {
        if (x == ex && y == ey) return;
        double rx = Math.abs(v[i]), ry = Math.abs(v[i + 1]);
        if (rx == 0 || ry == 0) {
            path.lineTo(ex, ey);
            return;
        }
        double rotation = Math.toRadians(v[i + 2]), sin = Math.sin(rotation), cos = Math.cos(rotation);
        boolean large = v[i + 3] != 0, sweep = v[i + 4] != 0;
        double dx = (x - ex) / 2, dy = (y - ey) / 2;
        double px = cos * dx + sin * dy, py = cos * dy - sin * dx;
        double scale = px * px / (rx * rx) + py * py / (ry * ry);
        if (scale > 1) {
            rx *= Math.sqrt(scale);
            ry *= Math.sqrt(scale);
        }
        double a = rx * rx * py * py, b = ry * ry * px * px;
        double coef = a + b == 0 ? 0 : Math.sqrt(Math.max(0, rx * rx * ry * ry - a - b) / (a + b));
        if (large == sweep) coef = -coef;
        double ox = coef * rx * py / ry, oy = -coef * ry * px / rx;
        double cx = cos * ox - sin * oy + (x + ex) / 2;
        double cy = sin * ox + cos * oy + (y + ey) / 2;
        double ux = (px - ox) / rx, uy = (py - oy) / ry;
        double vx = (-px - ox) / rx, vy = (-py - oy) / ry;
        double theta = Math.atan2(uy, ux);
        double delta = Math.atan2(ux * vy - uy * vx, ux * vx + uy * vy);
        if (sweep && delta < 0) delta += 2 * Math.PI;
        if (!sweep && delta > 0) delta -= 2 * Math.PI;
        int count = Math.max(1, (int)Math.ceil(Math.abs(delta) / (Math.PI / 2)));
        double step = delta / count, k = 4.0 / 3 * Math.tan(step / 4);
        float[] points = new float[6 * count];
        for (int j = 0; j < points.length; j += 6) {
            double c = Math.cos(theta), s = Math.sin(theta);
            points[j] = (float)(cx + rx * c * cos - ry * s * sin + k * (-rx * s * cos - ry * c * sin));
            points[j + 1] = (float)(cy + rx * c * sin + ry * s * cos + k * (-rx * s * sin + ry * c * cos));
            theta += step;
            c = Math.cos(theta);
            s = Math.sin(theta);
            double endX = cx + rx * c * cos - ry * s * sin, endY = cy + rx * c * sin + ry * s * cos;
            points[j + 2] = (float)(endX - k * (-rx * s * cos - ry * c * sin));
            points[j + 3] = (float)(endY - k * (-rx * s * sin + ry * c * cos));
            points[j + 4] = j + 6 == points.length ? ex : (float)endX;
            points[j + 5] = j + 6 == points.length ? ey : (float)endY;
        }
        for (float point : points) {
            if (!Float.isFinite(point) || scale > 1 && Math.abs(point) > 16777216) {
                path.lineTo(ex, ey);
                return;
            }
        }
        for (int j = 0; j < points.length; j += 6)
            path.cubicTo(points[j], points[j + 1], points[j + 2], points[j + 3], points[j + 4], points[j + 5]);
    }

    // Match the vector recorder's degree elevation before rounding to Android floats.
    private static float cubicControl(float end, float quadratic) {
        return (float)(end + 2.0 / 3.0 * ((double)quadratic - end));
    }

    static void pathData(Path path, String d) {
        Matcher commands = Pattern.compile("([MmLlHhVvCcSsQqTtAaZz])([^MmLlHhVvCcSsQqTtAaZz]*)").matcher(d);
        float x = 0, y = 0, x0 = 0, y0 = 0;
        float controlX = 0, controlY = 0;
        char previousCurve = 0;
        while (commands.find()) {
            char verb = commands.group(1).charAt(0);
            boolean rel = Character.isLowerCase(verb);
            char cmd = Character.toUpperCase(verb);
            float[] v = numbers(commands.group(2));
            if (cmd == 'Z') {
                path.close();
                previousCurve = 0;
                x = x0;
                y = y0;
                continue;
            }
            int stride = cmd == 'H' || cmd == 'V' ? 1 : cmd == 'C' ? 6 : cmd == 'A' ? 7
                    : cmd == 'Q' || cmd == 'S' ? 4 : 2;
            for (int i = 0; i + stride <= v.length; i += stride) {
                float ox = rel ? x : 0, oy = rel ? y : 0;
                // Each repeated segment reflects only the preceding curve of the same degree.
                char previous = previousCurve;
                previousCurve = 0;
                if (cmd == 'H') { x = ox + v[i]; path.lineTo(x, y); continue; }
                if (cmd == 'V') { y = oy + v[i]; path.lineTo(x, y); continue; }
                float endX = ox + v[i + stride - 2], endY = oy + v[i + stride - 1];
                if (cmd == 'M' && i == 0) {
                    path.moveTo(endX, endY);
                    x0 = endX;
                    y0 = endY;
                } else if (cmd == 'C' || cmd == 'S') {
                    float firstX = cmd == 'C' ? ox + v[i] : previous == 'C' ? 2 * x - controlX : x;
                    float firstY = cmd == 'C' ? oy + v[i + 1] : previous == 'C' ? 2 * y - controlY : y;
                    controlX = ox + v[i + stride - 4];
                    controlY = oy + v[i + stride - 3];
                    previousCurve = 'C';
                    path.cubicTo(firstX, firstY, controlX, controlY, endX, endY);
                } else if (cmd == 'Q' || cmd == 'T') {
                    controlX = cmd == 'Q' ? ox + v[i] : previous == 'Q' ? 2 * x - controlX : x;
                    controlY = cmd == 'Q' ? oy + v[i + 1] : previous == 'Q' ? 2 * y - controlY : y;
                    previousCurve = 'Q';
                    path.cubicTo(cubicControl(x, controlX), cubicControl(y, controlY),
                            cubicControl(endX, controlX), cubicControl(endY, controlY), endX, endY);
                } else if (cmd == 'A') {
                    arc(path, x, y, v, i, endX, endY);
                } else path.lineTo(endX, endY);
                x = endX;
                y = endY;
            }
        }
    }

    private Path clipPath(Node n, RectF box, int depth) {
        Path clip = new Path();
        if (depth > 12) return clip;
        for (Node child : n.children) {
            Path p = geometry(child);
            if (p == null) continue;
            if (clip.isEmpty()) clip.set(p);
            else clip.op(p, Path.Op.UNION);
        }
        if (n.get("clipPathUnits").equals("objectBoundingBox")) {
            Matrix m = new Matrix();
            m.setScale(box.width(), box.height());
            m.postTranslate(box.left, box.top);
            clip.transform(m);
        }
        Node outer = reference(n.get("clip-path"));
        if (outer != null) clip.op(clipPath(outer, box, depth + 1), Path.Op.INTERSECT);
        return clip;
    }

    private static float unit(String value, float size, boolean normalized) {
        return normalized && !value.endsWith("%") ? number(value) * size : length(value, size);
    }

    private Shader shader(Node n, RectF box, int depth) {
        if (depth > 12) return null;
        Node source = reference(n.get("href"));
        if (source == null) source = n;
        if (n.tag.equals("pattern")) {
            boolean relative = !source.get("patternUnits").equals("userSpaceOnUse");
            float w = unit(source.get("width"), box.width(), relative);
            float h = unit(source.get("height"), box.height(), relative);
            if (w <= 0 || h <= 0) return null;
            int iw = Math.min(1024, Math.max(1, Math.round(w * density)));
            int ih = Math.min(1024, Math.max(1, Math.round(h * density)));
            Bitmap tile = Bitmap.createBitmap(iw, ih, Bitmap.Config.ARGB_8888);
            Canvas c = new Canvas(tile);
            c.scale(iw / w, ih / h);
            float oldWidth = viewportWidth, oldHeight = viewportHeight;
            viewport(c, source, w, h);
            children(c, source, new Style(null, source), depth + 1);
            viewportWidth = oldWidth;
            viewportHeight = oldHeight;
            Shader out = new BitmapShader(tile, Shader.TileMode.REPEAT, Shader.TileMode.REPEAT);
            Matrix m = transform(n.get("patternTransform", source.get("patternTransform")));
            if (relative) m.preTranslate(box.left, box.top);
            m.preScale(w / iw, h / ih);
            out.setLocalMatrix(m);
            return out;
        }
        int count = source.children.size();
        if (count < 2) return null;
        float[] positions = new float[count];
        int[] colors = new int[count];
        for (int i = 0; i < count; i++) {
            Node stop = source.children.get(i);
            positions[i] = length(stop.get("offset"), 1);
            colors[i] = alpha(color(stop.get("stop-color", "#000000")), stop.num("stop-opacity", 1));
        }
        boolean relative = !source.get("gradientUnits").equals("userSpaceOnUse");
        float w = relative ? 1 : viewportWidth, h = relative ? 1 : viewportHeight;
        String spread = source.get("spreadMethod");
        Shader.TileMode mode = spread.equals("repeat") ? Shader.TileMode.REPEAT :
                spread.equals("reflect") ? Shader.TileMode.MIRROR : Shader.TileMode.CLAMP;
        Shader out;
        if (n.tag.equals("radialGradient")) {
            float x = length(source.get("cx", "50%"), w), y = length(source.get("cy", "50%"), h);
            float r = Math.max(.001f, length(source.get("r", "50%"), w));
            if (android.os.Build.VERSION.SDK_INT >= 31 && source.attrs.containsKey("fx")) {
                long[] packed = new long[count];
                for (int i = 0; i < count; i++) packed[i] = Color.pack(colors[i]);
                out = new RadialGradient(length(source.get("fx"), w), length(source.get("fy"), h),
                        length(source.get("fr"), w), x, y, r, packed, positions, mode);
            } else out = new RadialGradient(x, y, r, colors, positions, mode);
        } else out = new LinearGradient(length(source.get("x1"), w), length(source.get("y1"), h),
                length(source.get("x2", "100%"), w), length(source.get("y2"), h), colors, positions, mode);
        Matrix m = new Matrix();
        if (relative) {
            m.setTranslate(box.left, box.top);
            m.preScale(box.width(), box.height());
        }
        m.preConcat(transform(n.get("gradientTransform", source.get("gradientTransform"))));
        out.setLocalMatrix(m);
        return out;
    }

    private Paint paint(Style state, RectF bounds, boolean stroke, int depth) {
        String key = stroke ? "stroke" : "fill";
        String value = state.get(key, stroke ? "none" : "#000000");
        if (value.equals("none")) return null;
        Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        if (value.startsWith("url(")) {
            Node ref = reference(value);
            if (ref != null) p.setShader(shader(ref, bounds, depth + 1));
            value = value.substring(value.indexOf(')') + 1).trim();
        }
        if (p.getShader() == null) {
            int ink = color(value);
            if (ink == Color.TRANSPARENT) return null;
            p.setColor(ink);
        }
        p.setAlpha(Math.round(p.getAlpha() * state.num(key + "-opacity", 1)));
        if (stroke) {
            p.setStyle(Paint.Style.STROKE);
            p.setStrokeWidth(state.num("stroke-width", 1));
            String cap = state.get("stroke-linecap", "butt");
            if (cap.equals("round")) p.setStrokeCap(Paint.Cap.ROUND);
            if (cap.equals("square")) p.setStrokeCap(Paint.Cap.SQUARE);
            if (state.get("stroke-linejoin", "").equals("round")) p.setStrokeJoin(Paint.Join.ROUND);
            String dash = state.get("stroke-dasharray", "");
            if (!dash.isEmpty() && !dash.equals("none")) {
                float[] pattern = numbers(dash);
                if (pattern.length == 1) pattern = new float[]{pattern[0], pattern[0]};
                if (pattern.length >= 2 && pattern.length % 2 == 0)
                    p.setPathEffect(new DashPathEffect(pattern, state.num("stroke-dashoffset", 0)));
            }
        }
        return p;
    }

    private void shape(Canvas c, Node n, Style state, Path path, RectF bounds, int depth) {
        if (state.get("visibility", "").equals("hidden")) return;
        boolean firstStroke = n.get("paint-order").startsWith("stroke");
        for (int i = 0; i < 2; i++) {
            boolean stroke = (i == 0) == firstStroke;
            Paint p = paint(state, bounds, stroke, depth);
            if (p == null) continue;
            if (state.target >= 0 && !state.get("pointer-events", "").equals("none")) {
                Path region = path;
                if (stroke) {
                    region = new Path();
                    p.getFillPath(path, region);
                }
                hits.add(new Hit(state.target, region, c.getMatrix(), bitmap.getWidth(), bitmap.getHeight()));
            }
            if (stroke && n.get("vector-effect").equals("non-scaling-stroke")) {
                int saved = c.save();
                Path device = new Path();
                path.transform(c.getMatrix(), device);
                c.setMatrix(null);
                p.setStrokeWidth(p.getStrokeWidth() * density);
                c.drawPath(device, p);
                c.restoreToCount(saved);
            } else c.drawPath(path, p);
        }
        if (n.attrs.containsKey("marker") || n.attrs.containsKey("marker-start") || n.attrs.containsKey("marker-end"))
            markers(c, n, state, path, depth);
    }

    private void markers(Canvas c, Node n, Style state, Path path, int depth) {
        float[] pts = numbers(n.get("points"));
        float startAngle = 0, endAngle = 0;
        if (pts.length < 4) {
            PathMeasure measure = new PathMeasure(path, false);
            float[] pos = new float[2], tangent = new float[2];
            measure.getPosTan(0, pos, tangent);
            pts = new float[]{pos[0], pos[1], 0, 0};
            startAngle = (float) Math.toDegrees(Math.atan2(tangent[1], tangent[0]));
            measure.getPosTan(measure.getLength(), pos, tangent);
            pts[2] = pos[0];
            pts[3] = pos[1];
            endAngle = (float) Math.toDegrees(Math.atan2(tangent[1], tangent[0]));
        }
        for (int i = 0; i + 1 < pts.length; i += 2) {
            boolean start = i == 0, end = i + 2 == pts.length;
            Node marker = reference(n.get(start ? "marker-start" : end ? "marker-end" : "marker-mid", n.get("marker")));
            if (marker == null) continue;
            float angle = start ? startAngle : endAngle;
            if (n.attrs.containsKey("points")) {
                int a = start ? i : i - 2, b = end ? i : i + 2;
                angle = (float) Math.toDegrees(Math.atan2(pts[b + 1] - pts[a + 1], pts[b] - pts[a]));
            }
            String orient = marker.get("orient", "0");
            if (start && orient.equals("auto-start-reverse")) angle += 180;
            if (!orient.startsWith("auto")) angle = number(orient.replace("deg", ""));
            float factor = marker.get("markerUnits").equals("userSpaceOnUse") ? 1 : state.num("stroke-width", 1);
            int saved = c.save();
            float w = viewportWidth, h = viewportHeight;
            c.translate(pts[i], pts[i + 1]);
            c.rotate(angle);
            c.scale(factor, factor);
            viewport(c, marker, marker.num("markerWidth", 3), marker.num("markerHeight", 3));
            c.translate(-marker.num("refX", 0), -marker.num("refY", 0));
            children(c, marker, new Style(null, marker), depth + 1);
            viewportWidth = w;
            viewportHeight = h;
            c.restoreToCount(saved);
        }
    }

    private void text(Canvas c, Node n, Style style, float[] cursor, int depth) {
        if (n.attrs.containsKey("x")) cursor[0] = x(n, "x");
        if (n.attrs.containsKey("y")) cursor[1] = y(n, "y");
        cursor[0] += x(n, "dx");
        cursor[1] += y(n, "dy");
        if (!n.text.isEmpty()) {
            float advance = 0;
            for (int layer = 0; layer < 2; layer++) {
                Paint p = paint(style, new RectF(), layer == 1, depth);
                if (p == null) continue;
                p.setTypeface(Typeface.create(Typeface.DEFAULT, (int) style.num("font-weight", 400), false));
                p.setTextSize(style.num("font-size", 16));
                String anchor = style.get("text-anchor", "start");
                if (anchor.equals("middle")) p.setTextAlign(Paint.Align.CENTER);
                else if (anchor.equals("end")) p.setTextAlign(Paint.Align.RIGHT);
                float y = cursor[1];
                switch (style.get("dominant-baseline", "")) {
                    case "central": y -= (p.ascent() + p.descent()) / 2; break;
                    case "middle": y += p.getTextSize() * .25f; break;
                    case "hanging": y -= p.ascent() * .8f; break;
                }
                c.drawText(n.text, cursor[0], y, p);
                advance = p.measureText(n.text);
            }
            cursor[0] += advance;
        }
        for (Node child : n.children) text(c, child, new Style(style, child), cursor, depth + 1);
    }

    private void children(Canvas c, Node n, Style style, int depth) {
        for (Node child : n.children) drawNode(c, child, style, depth + 1);
    }

    private void drawNode(Canvas c, Node n, Style parent, int depth) {
        if (depth > 24 || n.get("display").equals("none") || n.tag.equals("defs")) return;
        int saved = c.save();
        float w = viewportWidth, h = viewportHeight;
        Style style = new Style(parent, n);
        Path path = geometry(n);
        RectF bounds = new RectF(0, 0, w, h);
        if (path != null) path.computeBounds(bounds, true);
        transform(c, n, bounds);
        Node clip = reference(n.get("clip-path"));
        if (clip != null) c.clipPath(clipPath(clip, bounds, 0));
        Paint layer = new Paint();
        layer.setAlpha(Math.round(n.num("opacity", 1) * 255));
        String blend = n.get("mix-blend-mode");
        if (!blend.isEmpty()) layer.setBlendMode(SvgEffects.blend(blend));
        Node mask = reference(n.get("mask"));
        String filter = n.get("filter");
        if (mask != null || !filter.isEmpty()) {
            Matrix transform = c.getMatrix();
            Bitmap src = Bitmap.createBitmap(bitmap.getWidth(), bitmap.getHeight(), Bitmap.Config.ARGB_8888);
            Canvas offscreen = new Canvas(src);
            offscreen.setMatrix(transform);
            contents(offscreen, n, style, path, bounds, depth);
            if (!filter.isEmpty()) {
                RectF mapped = new RectF();
                transform.mapRect(mapped, bounds);
                src = SvgEffects.filter(src, filter, reference(filter), mapped, transform.mapRadius(1));
            }
            if (mask != null) applyMask(src, mask, transform, bounds, depth);
            c.setMatrix(null);
            c.drawBitmap(src, 0, 0, layer);
        } else {
            if (layer.getAlpha() != 255 || !blend.isEmpty() || n.get("isolation").equals("isolate"))
                c.saveLayer(null, layer);
            contents(c, n, style, path, bounds, depth);
        }
        c.restoreToCount(saved);
        viewportWidth = w;
        viewportHeight = h;
    }

    private void contents(Canvas c, Node n, Style state, Path path, RectF box, int depth) {
        if (path != null) {
            shape(c, n, state, path, box, depth);
            return;
        }
        switch (n.tag) {
            case "g": children(c, n, state, depth); break;
            case "text": text(c, n, state, new float[2], depth); break;
            case "svg":
            case "use":
                boolean use = n.tag.equals("use");
                Node source = use ? reference(n.get("href")) : n;
                if (source == null) return;
                float w = x(n, "width"), h = y(n, "height");
                c.translate(x(n, "x"), y(n, "y"));
                if (!n.get("overflow").equals("visible")) c.clipRect(0, 0, w, h);
                viewport(c, source, w, h);
                children(c, source, use ? new Style(state, source) : state, depth);
                break;
            default:
                // foreignObject holds web-only HTML content.
                break;
        }
    }

    private void applyMask(Bitmap source, Node mask, Matrix transform, RectF box, int depth) {
        int w = source.getWidth(), h = source.getHeight();
        Bitmap stencil = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888);
        Canvas c = new Canvas(stencil);
        c.setMatrix(transform);
        if (mask.get("maskUnits").equals("userSpaceOnUse")) {
            float x = x(mask, "x"), y = y(mask, "y");
            c.clipRect(x, y, x + x(mask, "width"), y + y(mask, "height"));
        }
        if (mask.get("maskContentUnits").equals("objectBoundingBox")) {
            c.translate(box.left, box.top);
            c.scale(box.width(), box.height());
        }
        children(c, mask, new Style(null, mask), depth + 1);
        if (!mask.get("mask-type").equals("alpha")) {
            int[] pixels = new int[w * h];
            stencil.getPixels(pixels, 0, w, 0, 0, w, h);
            for (int i = 0; i < pixels.length; i++) {
                int p = pixels[i];
                float lum = .2126f * Color.red(p) + .7152f * Color.green(p) + .0722f * Color.blue(p);
                pixels[i] = Math.round(Color.alpha(p) * lum / 255) << 24;
            }
            stencil.setPixels(pixels, 0, w, 0, 0, w, h);
        }
        Paint paint = new Paint();
        paint.setBlendMode(BlendMode.DST_IN);
        new Canvas(source).drawBitmap(stencil, 0, 0, paint);
    }

    // CSS clip-path on an ordinary box clips the background and children.
    static final class ClipBox extends LinearLayout {
        private String value;
        private final Path clip = new Path();

        ClipBox(Context context, String value) {
            super(context);
            setOrientation(VERTICAL);
            this.value = value;
        }

        @Override protected void onSizeChanged(int w, int h, int oldW, int oldH) {
            super.onSizeChanged(w, h, oldW, oldH);
            shape(w, h);
        }

        void update(String path) {
            if (value.equals(path)) return;
            value = path;
            shape(getWidth(), getHeight());
            invalidate();
        }

        private void shape(int w, int h) {
            clip.rewind();
            if (value.startsWith("path(")) {
                pathData(clip, value.substring(5));
                float d = getResources().getDisplayMetrics().density;
                Matrix matrix = new Matrix();
                matrix.setScale(d, d);
                clip.transform(matrix);
                return;
            }
            float[] p = numbers(value);
            if (value.startsWith("polygon(")) {
                for (int i = 0; i + 1 < p.length; i += 2) {
                    float x = w * p[i] / 100, y = h * p[i + 1] / 100;
                    if (i == 0) clip.moveTo(x, y);
                    else clip.lineTo(x, y);
                }
                clip.close();
            } else if (value.startsWith("circle(") && p.length == 3) {
                clip.addCircle(w * p[1] / 100, h * p[2] / 100,
                        (float) Math.hypot(w, h) * p[0] / 141.421356f, Path.Direction.CW);
            } else if (value.startsWith("ellipse(") && p.length == 4) {
                float x = w * p[2] / 100, y = h * p[3] / 100;
                float rx = w * p[0] / 100, ry = h * p[1] / 100;
                clip.addOval(x - rx, y - ry, x + rx, y + ry, Path.Direction.CW);
            } else if (value.startsWith("inset(") && p.length == 6) {
                float d = getResources().getDisplayMetrics().density;
                float x = w * p[1] / 100, y = h * p[0] / 100;
                float a = w * p[2] / 100, b = p[4] * d, e = p[3] * d, f = h * p[5] / 100;
                clip.addRoundRect(new RectF(x, y, w - x, h - y), new float[]{a,b,e,f,a,b,e,f}, Path.Direction.CW);
            }
        }

        @Override public void draw(Canvas canvas) {
            int save = canvas.save();
            if (!clip.isEmpty()) canvas.clipPath(clip);
            super.draw(canvas);
            canvas.restoreToCount(save);
        }
    }
}

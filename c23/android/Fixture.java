package dev.exact.c23;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.Rect;
import android.graphics.Typeface;
import android.util.Xml;
import android.view.Gravity;
import android.view.View;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import java.io.ByteArrayInputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import org.xmlpull.v1.XmlPullParser;
import org.xmlpull.v1.XmlPullParserException;
import static dev.exact.c23.Native.decode;

/** Document layout for a Contract with an article and a navigation stack. */
final class Fixture {
    private final Main main;
    private final ScrollView page;
    private final View[] views;
    private final Forma style;
    private String location;
    private final Runnable position = this::position;

    Fixture(Main main, ScrollView page, View[] views, Forma style) {
        this.main = main;
        this.page = page;
        this.views = views;
        this.style = style;
        // An explicit launch intent can name a local destination. No
        // network access or intent forwarding is involved in navigation.
        String path = main.getIntent().getDataString();
        if (path != null && path.startsWith("/") && !path.startsWith("//"))
            Native.go(path.getBytes(StandardCharsets.UTF_8));
    }

    private int dp(int value) {
        return Math.round(main.getResources().getDisplayMetrics().density * value);
    }

    View create(int i) {
        String tag = decode(Native.tag(i));
        if ("nav".equals(tag)) return new Orientation.Wrap(main, dp(12), 0);
        if ("image".equals(tag)) return new Picture(main, i, "lazy".equals(style.prop(i, "loading")));
        if ("tr".equals(tag) || "header".equals(tag)) {
            LinearLayout box = new LinearLayout(main);
            box.setOrientation(tag.equals("tr") ? LinearLayout.HORIZONTAL : LinearLayout.VERTICAL);
            return box;
        }
        return null;
    }

    void prepare(int i, View view) {
        String tag = decode(Native.tag(i));
        if (i == 0) view.setPadding(dp(8), dp(8), dp(8), dp(8));
        if ("link".equals(tag)) {
            view.setPadding(0, dp(9), 0, dp(9));
            view.setMinimumHeight(dp(40));
        }
        if ("polite".equals(style.prop(i, "aria-live")))
            view.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_POLITE);
        if (Native.kind(i) != Native.TEXT || !(view instanceof TextView)) return;
        TextView text = (TextView)view;
        int parent = Native.parent(i);
        String container = parent < 0 ? "" : decode(Native.tag(parent));
        if ("link".equals(container) || Native.kind(parent) == Native.BUTTON) return;
        if ("th".equals(container)) {
            text.setTypeface(Typeface.DEFAULT_BOLD);
            text.setAccessibilityHeading(true);
        }
        if ("caption".equals(container)) text.setGravity(Gravity.CENTER_HORIZONTAL);
        if ("markdown".equals(style.prop(i, "markup"))) {
            text.setTypeface(Typeface.MONOSPACE);
            text.setTextSize(14);
        }
        if (container.equals("section") || container.equals("td") || container.equals("th"))
            text.setTextIsSelectable(true);
        text.setPadding(0, dp(Native.heading(i) == 0 ? 4 : 12), 0, dp(4));
    }

    String content(int i, String value) {
        if ("markdown".equals(style.prop(i, "markup")) && value.startsWith("```\n")
                && value.endsWith("\n```") && value.length() >= 8)
            return value.substring(4, value.length() - 4);
        return value;
    }

    void sync() {
        String next = decode(Native.location());
        if (next.equals(location)) return;
        page.removeCallbacks(position);
        location = next;
        page.post(position);
    }

    private void position() {
        int hash = location.indexOf('#');
        if (hash >= 0) {
            String id = location.substring(hash + 1);
            for (int i = 0; i < views.length; i++) {
                if (views[i] == null || Native.visible(i) == 0 || !id.equals(decode(Native.domId(i)))) continue;
                Rect r = new Rect();
                page.offsetDescendantRectToMyCoords(views[i], r);
                page.scrollTo(0, Math.max(0, r.top - page.getPaddingTop()));
                return;
            }
        }
        page.scrollTo(0,0);
    }

    /** Local, compiled artwork. The two SVG assets only require paths,
     * rectangles and ellipses with solid fills and strokes. */
    static final class Picture extends View {
        private final int node, width, height;
        private final float density;
        private final ArrayList<Shape> shapes = new ArrayList<>();
        private boolean loaded;

        Picture(Context context, int node, boolean lazy) {
            super(context);
            this.node = node;
            width = Math.max(1, Native.width(node));
            height = Math.max(1, Native.height(node));
            density = getResources().getDisplayMetrics().density;
            if (!lazy) load();
        }

        @Override protected void onMeasure(int w, int h) {
            int size = resolveSize(Math.round(width*density), w);
            setMeasuredDimension(size, resolveSize(Math.round((float)size*height/width), h));
        }

        private static float number(XmlPullParser parser, String name) {
            String value = parser.getAttributeValue(null, name);
            return value == null ? 0 : Float.parseFloat(value);
        }

        private void load() {
            loaded = true;
            byte[] data = Native.asset(node);
            if (data == null) return;
            try {
                XmlPullParser xml = Xml.newPullParser();
                xml.setInput(new ByteArrayInputStream(data), "UTF-8");
                for (int next = xml.next(); next != XmlPullParser.END_DOCUMENT; next = xml.next()) {
                    if (next != XmlPullParser.START_TAG) continue;
                    Path path = new Path();
                    switch (xml.getName()) {
                        case "path":
                            Svg.pathData(path, xml.getAttributeValue(null, "d"));
                            break;
                        case "rect":
                            float x = number(xml, "x"), y = number(xml, "y");
                            path.addRect(x, y, x+number(xml,"width"), y+number(xml,"height"), Path.Direction.CW);
                            break;
                        case "ellipse":
                            float cx = number(xml, "cx"), cy = number(xml, "cy");
                            float rx = number(xml, "rx"), ry = number(xml, "ry");
                            path.addOval(cx-rx, cy-ry, cx+rx, cy+ry, Path.Direction.CW);
                            break;
                        default: continue;
                    }
                    String fill = xml.getAttributeValue(null, "fill");
                    String stroke = xml.getAttributeValue(null, "stroke");
                    if (fill == null || !"none".equals(fill))
                        shapes.add(new Shape(path, fill == null ? "#000000" : fill, 0));
                    if (stroke != null && !"none".equals(stroke))
                        shapes.add(new Shape(path, stroke, Math.max(1,number(xml,"stroke-width"))));
                }
            } catch (IOException | XmlPullParserException | IllegalArgumentException badAsset) {
                shapes.clear();
            }
        }

        @Override protected void onDraw(Canvas canvas) {
            if (!loaded) load();
            int saved = canvas.save();
            canvas.scale(getWidth()/(float)width, getHeight()/(float)height);
            for (Shape shape : shapes) canvas.drawPath(shape.path, shape.paint);
            canvas.restoreToCount(saved);
        }

        static final class Shape {
            final Path path;
            final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
            Shape(Path path, String color, float stroke) {
                this.path = path;
                paint.setColor(Color.parseColor(color));
                if (stroke > 0) {
                    paint.setStyle(Paint.Style.STROKE);
                    paint.setStrokeWidth(stroke);
                }
            }
        }
    }
}

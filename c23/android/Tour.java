package dev.exact.c23;

import android.app.DatePickerDialog;
import android.app.Dialog;
import android.app.TimePickerDialog;
import android.content.Context;
import android.graphics.Typeface;
import android.graphics.fonts.Font;
import android.graphics.fonts.FontFamily;
import android.graphics.fonts.FontStyle;
import android.text.TextUtils;
import android.util.Log;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.SeekBar;
import android.widget.TextView;
import java.io.IOException;
import java.math.BigDecimal;
import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;
import java.time.LocalDate;
import java.time.LocalTime;
import java.time.format.DateTimeFormatter;
import java.time.format.DateTimeParseException;
import java.time.format.FormatStyle;
import java.util.ArrayList;
import java.util.Locale;
import static dev.exact.c23.Native.decode;

final class Tour {
    private final Main main;
    private final Runnable refresh;
    private final Forma forma;
    private final ArrayList<Face> faces = new ArrayList<>();
    private final float density;
    private Dialog picker;

    private static final class Face {
        final String family;
        final int weight;
        final boolean italic;
        final Typeface type;

        Face(int j) throws IOException {
            family = decode(Native.faceName(j));
            weight = Native.faceWeight(j);
            italic = Native.faceItalic(j) != 0;
            byte[] bytes = Native.faceData(j);
            if (bytes == null) throw new IOException("Missing font data");
            ByteBuffer data = ByteBuffer.allocateDirect(bytes.length);
            data.put(bytes).flip();
            Font font = new Font.Builder(data).setWeight(weight)
                    .setSlant(italic ? FontStyle.FONT_SLANT_ITALIC : FontStyle.FONT_SLANT_UPRIGHT).build();
            type = new Typeface.CustomFallbackBuilder(new FontFamily.Builder(font).build())
                    .setStyle(font.getStyle()).build();
        }
    }

    Tour(Main main, Forma forma, Runnable refresh) {
        this.main = main;
        this.forma = forma;
        this.refresh = refresh;
        density = main.getResources().getDisplayMetrics().density;
        for (int j = 0; j < Native.faceCount(); j++) {
            try { faces.add(new Face(j)); }
            catch (IOException | IllegalArgumentException e) { Log.w("Exact", "Cannot load face " + j, e); }
        }
    }

    private String inherit(int i, String key) {
        for (int p = i; p >= 0; p = Native.parent(p))
            if (forma.has(p, key)) return forma.prop(p, key);
        return "";
    }

    private Typeface choose(int i) {
        String family = inherit(i, "font-family");
        int weight = (int)Forma.number(inherit(i, "font-weight"));
        if (weight == 0) weight = 400;
        boolean italic = "italic".equals(inherit(i, "font-style"));
        return face(family, weight, italic);
    }

    Typeface face(String family, int weight, boolean italic) {
        int best = Integer.MAX_VALUE;
        Typeface match = null;
        for (Face face : faces) {
            if (!face.family.equals(family)) continue;
            int d = Math.abs(weight - face.weight) + (face.italic != italic ? 1000 : 0);
            if (d < best) {
                best = d;
                match = face.type;
            }
        }
        return match;
    }

    private int px(int i, String key) { return Math.round(Forma.number(forma.prop(i, key)) * density); }

    void prepare(int i, View view) {
        if (view instanceof Material.RichButton) {
            Material.RichButton button = (Material.RichButton)view;
            button.setOrientation("column".equals(forma.prop(i, "flex-direction"))
                    ? LinearLayout.VERTICAL : LinearLayout.HORIZONTAL);
            button.setMinimumHeight(0);
        }
        int width = px(i, "min-width"), height = px(i, "min-height");
        if (width > 0) view.setMinimumWidth(width);
        if (height > 0) view.setMinimumHeight(height);
        if (view instanceof TextView && !(view instanceof DateField)) {
            TextView text = (TextView)view;
            text.setIncludeFontPadding(false);
            int lines = Math.round(Forma.number(forma.prop(i, "line-clamp")));
            if (lines > 0) {
                text.setMaxLines(lines);
                text.setEllipsize(TextUtils.TruncateAt.END);
            }
        }
    }

    void update(int i, View view) {
        if (view.getLayoutParams() instanceof LinearLayout.LayoutParams) {
            LinearLayout.LayoutParams lp = (LinearLayout.LayoutParams)view.getLayoutParams();
            int left = px(i, "margin-left"), right = px(i, "margin-right"), bottom = px(i, "margin-bottom");
            if (lp.leftMargin != left || lp.rightMargin != right || lp.bottomMargin != bottom) {
                lp.leftMargin = left;
                lp.rightMargin = right;
                lp.bottomMargin = bottom;
                view.setLayoutParams(lp);
            }
        }
        if (view instanceof TextView) {
            TextView text = (TextView)view;
            Typeface type = choose(i);
            if (type != null) text.setTypeface(type);
            String height = forma.prop(i, "line-height");
            if (!height.isEmpty()) {
                float unit = height.endsWith("px") ? density : text.getTextSize();
                int pixels = Math.round(Forma.number(height) * unit);
                if (pixels > 0) text.setLineHeight(pixels);
            }
            if (forma.prop(i, "text-align").equals("right")) text.setGravity(Gravity.END);
        }
        if (view instanceof Scale) ((Scale)view).read();
    }

    View create(int i) {
        switch (forma.prop(i, "type")) {
            case "range": return new Scale(i);
            case "date": case "time": case "datetime-local": return new DateField(i);
        }
        if ("space-between".equals(forma.prop(i, "justify-content")) &&
                (Native.kind(i) == Native.ROW || Native.kind(i) == Native.COLUMN))
            return new Space(main, Native.kind(i) == Native.ROW);
        String max = forma.prop(i, "max-width");
        if (max.endsWith("%") && Native.kind(i) == Native.COLUMN)
            return new Bubble(main, Forma.number(max.substring(0, max.length() - 1)) / 100);
        return null;
    }

    private void commit(int i, String value) {
        Native.clock();
        if (Native.input(i, value.getBytes(StandardCharsets.UTF_8)) != 0) refresh.run();
    }

    void destroy() {
        if (picker != null) picker.dismiss();
        picker = null;
    }

    final class DateField extends Button {
        final int node;
        private final String type;
        DateField(int i) {
            super(main);
            node = i;
            type = forma.prop(i, "type");
            setAllCaps(false);
            setTextSize(TypedValue.COMPLEX_UNIT_DIP, 15);
            setOnClickListener(v -> pick());
        }

        String format(String raw) {
            try {
                DateTimeFormatter date = DateTimeFormatter.ofLocalizedDate(FormatStyle.SHORT);
                DateTimeFormatter time = DateTimeFormatter.ofLocalizedTime(FormatStyle.SHORT);
                String[] pair = raw.split("T");
                if ("date".equals(type)) return date.format(LocalDate.parse(raw));
                if ("time".equals(type)) return time.format(LocalTime.parse(raw));
                if (pair.length == 2) return date.format(LocalDate.parse(pair[0])) + " " + time.format(LocalTime.parse(pair[1]));
            } catch (DateTimeParseException ignored) {}
            return raw;
        }

        private void pick() {
            String raw = decode(Native.text(node));
            if ("time".equals(type)) {
                time("", LocalTime.parse(raw));
                return;
            }
            String[] pair = raw.split("T");
            LocalDate date = LocalDate.parse(pair[0]);
            picker = new DatePickerDialog(main, (v, year, month, day) -> {
                String selected = LocalDate.of(year, month + 1, day).toString();
                if (pair.length == 2) time(selected + "T", LocalTime.parse(pair[1]));
                else commit(node, selected);
            }, date.getYear(), date.getMonthValue() - 1, date.getDayOfMonth());
            picker.show();
        }

        private void time(String prefix, LocalTime initial) {
            picker = new TimePickerDialog(main, (v, h, m) ->
                    commit(node, String.format(Locale.ROOT, "%s%02d:%02d", prefix, h, m)),
                    initial.getHour(), initial.getMinute(), android.text.format.DateFormat.is24HourFormat(main));
            picker.show();
        }
    }

    private final class Scale extends SeekBar {
        final int node;
        final BigDecimal min, step;
        Scale(int i) {
            super(main);
            node = i;
            min = new BigDecimal(forma.prop(i, "min"));
            step = new BigDecimal(forma.prop(i, "step"));
            setMax(progress(forma.prop(i, "max")));
            setKeyProgressIncrement(1);
            setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
                public void onStartTrackingTouch(SeekBar bar) {}
                public void onStopTrackingTouch(SeekBar bar) {}
                public void onProgressChanged(SeekBar bar, int n, boolean user) {
                    if (user) commit(node, min.add(step.multiply(BigDecimal.valueOf(n))).toPlainString());
                }
            });
        }

        private int progress(String value) { return new BigDecimal(value).subtract(min).divide(step).intValue(); }
        void read() { setProgress(progress(forma.prop(node, "value"))); }
    }

    private static final class Bubble extends LinearLayout {
        private final float fraction;
        Bubble(Context context, float fraction) {
            super(context);
            this.fraction = fraction;
            setOrientation(VERTICAL);
        }
        @Override protected void onMeasure(int widthSpec, int heightSpec) {
            int width = Math.round(MeasureSpec.getSize(widthSpec) * fraction);
            super.onMeasure(MeasureSpec.makeMeasureSpec(width, MeasureSpec.AT_MOST), heightSpec);
        }
    }

    private static final class Space extends LinearLayout {
        Space(Context context, boolean horizontal) {
            super(context);
            setOrientation(horizontal ? HORIZONTAL : VERTICAL);
        }

        @Override protected void onLayout(boolean changed, int x, int y, int right, int bottom) {
            super.onLayout(changed, x, y, right, bottom);
            boolean horizontal = getOrientation() == HORIZONTAL;
            int count = 0, extent = 0;
            for (int j = 0; j < getChildCount(); j++) {
                View child = getChildAt(j);
                if (child.getVisibility() != GONE) {
                    count++;
                    extent = Math.max(extent, horizontal ? child.getRight() : child.getBottom());
                }
            }
            if (count < 2) return;
            int free = (horizontal ? getWidth() - getPaddingRight() : getHeight() - getPaddingBottom()) - extent;
            if (free <= 0) return;
            int n = 0;
            for (int j = 0; j < getChildCount(); j++) {
                View child = getChildAt(j);
                if (child.getVisibility() == GONE) continue;
                int delta = n++ * free / (count - 1);
                if (horizontal) child.offsetLeftAndRight(delta);
                else child.offsetTopAndBottom(delta);
            }
        }
    }
}

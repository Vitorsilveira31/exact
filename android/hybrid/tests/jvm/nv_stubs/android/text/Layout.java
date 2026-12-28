package android.text;

import android.graphics.Canvas;
import android.graphics.Path;
import android.text.style.CharacterStyle;
import android.text.style.MetricAffectingSpan;
import android.text.style.ReplacementSpan;
import java.util.ArrayList;

/** Left-to-right lines of 20 px and the spacing asked between them, with characters of 10 px. They break after a space, or inside a word that is wider. */
public abstract class Layout {
    public enum Alignment { ALIGN_NORMAL, ALIGN_OPPOSITE, ALIGN_CENTER, ALIGN_LEFT, ALIGN_RIGHT }

    int extra;
    private final CharSequence source;
    private final String text;
    private final TextPaint paint;
    private final ArrayList<Integer> starts = new ArrayList<>();
    public int drawsForTest;

    Layout(CharSequence source, TextPaint paint, int width) {
        this.source = source;
        text = source.toString();
        this.paint = paint;
        int fits = width / 10;
        for (int start = 0; start < text.length(); ) {
            starts.add(start);
            int space = text.lastIndexOf(' ', start + fits) + 1;
            start = text.length() - start <= fits ? text.length() : space > start ? space : start + Math.max(1, fits);
        }
        starts.add(text.length());
    }

    /** The runs of a first line, or every line of a text without runs. A span that replaces letters draws itself. */
    public void draw(Canvas canvas) {
        drawsForTest++;
        if (!(source instanceof Spanned spanned)) return;
        var runs = spanned.getSpans(0, text.length(), MetricAffectingSpan.class);
        for (var span : runs) {
            int from = spanned.getSpanStart(span), to = spanned.getSpanEnd(span);
            if (span instanceof ReplacementSpan place) {
                place.draw(canvas, source, from, to, from * 10, 0, 16, 20, new TextPaint(paint));
                continue;
            }
            var run = new TextPaint(paint);
            span.updateDrawState(run);
            drawRun(canvas, spanned, run, from, to, 0);
        }
        if (runs.length > 0) return;
        for (int line = 0; line < getLineCount(); line++) {
            drawRun(canvas, spanned, new TextPaint(paint), getLineStart(line), getLineVisibleEnd(line), line);
        }
    }

    /** The letters from one offset to another over their background, and the lines on them. */
    private void drawRun(Canvas canvas, Spanned spanned, TextPaint run, int from, int to, int line) {
        for (var style : spanned.getSpans(from, to, CharacterStyle.class)) {
            if (!(style instanceof MetricAffectingSpan)) style.updateDrawState(run);
        }
        int origin = getLineStart(line);
        float left = (from - origin) * 10, right = (to - origin) * 10, top = getLineTop(line);
        var ground = new TextPaint(0);
        ground.setColor(run.bgColor);
        if (run.bgColor != 0) canvas.drawRect(left, top, right, top + 20, ground);
        float baseline = top + 16 + run.baselineShift;
        canvas.drawText(text.substring(from, to), left, baseline, run);
        // The three strokes of AOSP's `TextLine.drawStroke`.
        float under = baseline + run.getUnderlinePosition(), through = baseline + run.getStrikeThruPosition();
        if (run.underlineColor != 0) stroke(canvas, left, right, under, run.underlineThickness, run.underlineColor, run);
        if (run.isUnderlineText()) stroke(canvas, left, right, under, 1, run.getColor(), run);
        if (run.isStrikeThruText()) stroke(canvas, left, right, through, 1, run.getColor(), run);
    }

    private static void stroke(Canvas canvas, float left, float right, float top, float thickness, int color, TextPaint run) {
        var line = new TextPaint(run);
        line.setColor(color);
        canvas.drawRect(left, top, right, top + thickness, line);
    }

    public final CharSequence getText() { return source; }
    public final int getLineCount() { return starts.size() - 1; }
    public int getHeight() { return getLineCount() * (20 + extra) - extra; }
    public float getSpacingAdd() { return extra; }
    public int getLineBaseline(int line) { return getLineTop(line) + 16; }
    /** The letters of a line, and the span's own size in place of the letters that it replaces. */
    public float getLineWidth(int line) {
        int start = getLineStart(line), end = getLineVisibleEnd(line);
        float width = (end - start) * 10;
        if (source instanceof Spanned spanned) {
            for (var span : spanned.getSpans(start, end, ReplacementSpan.class)) {
                int from = spanned.getSpanStart(span), to = spanned.getSpanEnd(span);
                width += span.getSize(paint, source, from, to, null) - (to - from) * 10;
            }
        }
        return width;
    }

    public final TextPaint getPaint() { return paint; }
    public int getLineStart(int line) { return starts.get(line); }
    public int getLineVisibleEnd(int line) { return getLineStart(line) + text.substring(getLineStart(line), getLineStart(line + 1)).stripTrailing().length(); }
    public int getLineForVertical(int y) { return Math.max(0, Math.min(starts.size() - 2, y / (20 + extra))); }
    public int getLineForOffset(int offset) {
        int line = 0;
        while (line < starts.size() - 2 && getLineStart(line + 1) <= offset) line++;
        return line;
    }
    public int getOffsetForHorizontal(int line, float x) {
        return getLineStart(line) + Math.max(0, Math.min(getLineVisibleEnd(line) - getLineStart(line), Math.round(x / 10)));
    }
    public float getPrimaryHorizontal(int offset) { return (offset - getLineStart(getLineForOffset(offset))) * 10; }
    public float getSecondaryHorizontal(int offset) { return getPrimaryHorizontal(offset); }
    public float getLineLeft(int line) { return 0; }
    public float getLineRight(int line) { return (getLineVisibleEnd(line) - getLineStart(line)) * 10; }
    public int getEllipsisCount(int line) { return 0; }
    public int getEllipsisStart(int line) { return 0; }
    public int getLineTop(int line) { return line * (20 + extra); }
    public int getLineBottom(int line) { return getLineTop(line) + 20; }
    public int getParagraphDirection(int line) { return 1; }
    public boolean isRtlCharAt(int offset) { return false; }
    /** One box around all of the lines. */
    public void getSelectionPath(int start, int end, Path path) {
        int first = getLineForOffset(start), last = getLineForOffset(end - 1);
        float left = first == last ? getPrimaryHorizontal(start) : 0;
        path.reset();
        path.addRect(left, getLineTop(first), getPrimaryHorizontal(end - 1) + 10, getLineBottom(last), Path.Direction.CW);
    }
}

package android.text;

import android.graphics.Path;
import java.util.ArrayList;

/** Left-to-right lines of 20 px with characters of 10 px. They break after a space. */
public abstract class Layout {
    private final String text;
    private final TextPaint paint;
    private final ArrayList<Integer> starts = new ArrayList<>();

    Layout(CharSequence source, TextPaint paint, int width) {
        text = source.toString();
        this.paint = paint;
        int fits = width / 10;
        for (int start = 0; start < text.length(); ) {
            starts.add(start);
            start = text.length() - start <= fits ? text.length() : text.lastIndexOf(' ', start + fits) + 1;
        }
        starts.add(text.length());
    }

    public final TextPaint getPaint() { return paint; }
    public int getLineStart(int line) { return starts.get(line); }
    public int getLineVisibleEnd(int line) { return getLineStart(line) + text.substring(getLineStart(line), getLineStart(line + 1)).stripTrailing().length(); }
    public int getLineForVertical(int y) { return Math.max(0, Math.min(starts.size() - 2, y / 20)); }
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
    public int getLineTop(int line) { return line * 20; }
    public int getLineBottom(int line) { return line * 20 + 20; }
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

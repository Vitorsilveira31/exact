package android.text;

public class TextUtils {
    public enum TruncateAt { START, MIDDLE, END }

    public static CharSequence ellipsize(CharSequence text, TextPaint paint, float width, TruncateAt where) {
        int fits = (int) (width / paint.measureText("x"));
        return text.length() <= fits ? text : text.subSequence(0, Math.max(0, fits - 1)) + "\u2026";
    }
}

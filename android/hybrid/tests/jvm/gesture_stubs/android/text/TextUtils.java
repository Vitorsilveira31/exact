package android.text;

public class TextUtils {
    public enum TruncateAt { END, MIDDLE }

    /** Cuts to the letters that fit. */
    public static CharSequence ellipsize(CharSequence text, TextPaint paint, float width, TruncateAt where) {
        return text.subSequence(0, Math.min(text.length(), (int) (width / 10)));
    }
}

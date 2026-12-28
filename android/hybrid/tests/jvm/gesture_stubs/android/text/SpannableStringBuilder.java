package android.text;

import java.lang.reflect.Array;
import java.util.ArrayList;
import java.util.List;

/** Appended text and the spans of its pieces. */
public class SpannableStringBuilder implements Spannable {
    private record Piece(Object span, int start, int end) {}

    private final StringBuilder text = new StringBuilder();
    private final List<Piece> pieces = new ArrayList<>();

    public static SpannableStringBuilder valueOf(CharSequence source) { return new SpannableStringBuilder().append(source); }

    public SpannableStringBuilder append(CharSequence piece) {
        int start = text.length();
        text.append(piece);
        if (piece instanceof Spanned spans) {
            for (var span : spans.getSpans(0, piece.length(), Object.class)) {
                setSpan(span, start + spans.getSpanStart(span), start + spans.getSpanEnd(span), spans.getSpanFlags(span));
            }
        }
        return this;
    }

    public SpannableStringBuilder append(CharSequence piece, Object span, int flags) {
        int start = text.length();
        text.append(piece);
        setSpan(span, start, text.length(), flags);
        return this;
    }

    @Override
    public void setSpan(Object span, int start, int end, int flags) { pieces.add(new Piece(span, start, end)); }

    @Override
    public void removeSpan(Object span) { pieces.removeIf(piece -> piece.span == span); }

    @Override
    @SuppressWarnings("unchecked")
    public <T> T[] getSpans(int start, int end, Class<T> type) {
        return pieces.stream().filter(piece -> type.isInstance(piece.span) && piece.start < end && piece.end > start)
                .map(Piece::span).toArray(size -> (T[]) Array.newInstance(type, size));
    }

    private Piece of(Object span) { return pieces.stream().filter(piece -> piece.span == span).findFirst().orElseThrow(); }

    @Override public int getSpanStart(Object span) { return of(span).start; }
    @Override public int getSpanEnd(Object span) { return of(span).end; }
    @Override public int getSpanFlags(Object span) { return SPAN_EXCLUSIVE_EXCLUSIVE; }
    @Override public int nextSpanTransition(int start, int limit, Class type) { throw new UnsupportedOperationException(); }
    @Override public int length() { return text.length(); }
    @Override public char charAt(int index) { return text.charAt(index); }
    @Override public CharSequence subSequence(int start, int end) { return text.substring(start, end); }
    @Override public String toString() { return text.toString(); }
}

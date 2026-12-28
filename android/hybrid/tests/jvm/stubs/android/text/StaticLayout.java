package android.text;

// Record only the requested spacing and alignment. This stub does not advance lines or lay out glyphs.
public class StaticLayout {
    private CharSequence text;
    private TextPaint paint;
    private float extra;
    private Layout.Alignment alignment;

    public Layout.Alignment getAlignment() {
        return alignment;
    }

    public final TextPaint getPaint() {
        return paint;
    }

    public CharSequence getText() {
        return text;
    }

    public float getSpacingAdd() {
        return extra;
    }

    public static class Builder {
        private final StaticLayout layout = new StaticLayout();

        public static Builder obtain(CharSequence text, int start, int end, TextPaint paint, int width) {
            Builder builder = new Builder();
            builder.layout.text = text;
            builder.layout.paint = paint;
            return builder;
        }

        public Builder setAlignment(Layout.Alignment alignment) {
            layout.alignment = alignment;
            return this;
        }

        public Builder setIncludePad(boolean includePad) {
            return this;
        }

        public Builder setUseLineSpacingFromFallbacks(boolean fallbacks) {
            return this;
        }

        public Builder setLineSpacing(float add, float multiplier) {
            if (multiplier != 1f) throw new AssertionError(multiplier);
            layout.extra = add;
            return this;
        }

        public StaticLayout build() {
            return layout;
        }
    }
}

package android.text;

public class StaticLayout extends Layout {
    private StaticLayout(CharSequence text, TextPaint paint, int width) { super(text, paint, width); }

    public static class Builder {
        private StaticLayout layout;

        public static Builder obtain(CharSequence text, int start, int end, TextPaint paint, int width) {
            var builder = new Builder();
            builder.layout = new StaticLayout(text, paint, width);
            return builder;
        }

        public Builder setAlignment(Layout.Alignment alignment) { return this; }
        public Builder setIncludePad(boolean pad) { return this; }
        public Builder setUseLineSpacingFromFallbacks(boolean fallbacks) { return this; }
        public Builder setLineSpacing(float add, float multiplier) { layout.extra = (int) add; return this; }
        public StaticLayout build() { return layout; }
    }
}

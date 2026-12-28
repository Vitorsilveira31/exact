package android.view;

public interface WindowManager {
    Display getDefaultDisplay();

    class LayoutParams extends ViewGroup.LayoutParams {
        public static final int FLAG_BLUR_BEHIND = 0x4;
        public int flags;
        public float dimAmount = -1f;
        private int blur;

        public LayoutParams() { super(MATCH_PARENT, MATCH_PARENT); }

        public int getBlurBehindRadius() {
            requireApi31();
            return blur;
        }

        public void setBlurBehindRadius(int radius) {
            requireApi31();
            blur = radius;
        }

        private static void requireApi31() {
            if (android.os.Build.VERSION.SDK_INT < 31) throw new NoSuchMethodError("blurBehindRadius");
        }
    }
}

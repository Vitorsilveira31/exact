package android.content.res;

/** Black, and paler for a disabled view. */
public class ColorStateList {
    public static ColorStateList valueOf(int color) { return new ColorStateList(); }
    public int getDefaultColor() { return 0xff000000; }
    public int getColorForState(int[] states, int otherwise) { return states.length == 0 ? 0x42000000 : otherwise; }
}

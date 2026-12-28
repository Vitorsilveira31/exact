package android.view;

public final class InputDevice {
    public static final int SOURCE_CLASS_POINTER = 0x2;
    public static final int SOURCE_TOUCHSCREEN = 0x1002;
    public static final int SOURCE_MOUSE = 0x2002;
    public static final int SOURCE_STYLUS = 0x4002;

    public static final class MotionRange {}

    private final boolean senses;

    InputDevice(boolean senses) { this.senses = senses; }

    /** The range of the pressure, or null on a screen that cannot measure it. */
    public MotionRange getMotionRange(int axis, int source) { return senses ? new MotionRange() : null; }
}

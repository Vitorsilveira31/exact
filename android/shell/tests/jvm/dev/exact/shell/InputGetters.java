package dev.exact.shell;

/** The getters that the shell reads from a MotionEvent and a KeyEvent below API 31. */
public final class InputGetters {
    private InputGetters() {}

    public static final class Motion {
        private static final int[] IDS = {17, 29};

        public int getActionMasked() { return 6; }
        public int getActionIndex() { return 1; }
        public int getFlags() { return 0x20; }
        public int getSource() { return 0x01000010; }
        public int getDeviceId() { return 19; }
        public long getEventTime() { return 4_000_000_007L; }
        public int getPointerCount() { return IDS.length; }
        public int getPointerId(int pointer) { return IDS[pointer]; }
        public float getX(int pointer) { return 100 + pointer; }
        public float getY(int pointer) { return 200 + pointer; }
        public int getHistorySize() { return 2; }
        public long getHistoricalEventTime(int past) { return past == 0 ? Long.MIN_VALUE : 4_000_000_002L; }
        public float getHistoricalX(int pointer, int past) { return 10 * past + pointer; }
        public float getHistoricalY(int pointer, int past) { return 10 * past + pointer + 0.5f; }
        public float getAxisValue(int axis) { return axis == 17 ? 0 : axis / 32f; }
    }

    public static final class Key {
        public int getSource() { return 0x0101; }
        public int getAction() { return 1; }
        public int getDeviceId() { return 19; }
        public int getKeyCode() { return 29; }
        public int getScanCode() { return 71; }
        public int getRepeatCount() { return 3; }
        public long getEventTime() { return 5_000_000_009L; }
        public int getFlags() { return 0x20; }
    }

    /** A device whose driver fails after its first axes were read. */
    public static final class BrokenPad {
        public int getSource() { return 0x01000010; }
        public int getDeviceId() { return 19; }
        public long getEventTime() { return Long.MAX_VALUE; }
        public float getAxisValue(int axis) {
            if (axis == 14) throw new IllegalStateException("axis");
            return axis;
        }
    }
}

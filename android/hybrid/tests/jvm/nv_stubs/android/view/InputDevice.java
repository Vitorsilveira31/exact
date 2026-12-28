package android.view;

import java.util.Map;
import java.util.TreeMap;

public final class InputDevice {
    public static final int SOURCE_CLASS_POINTER = 0x2;
    public static final int SOURCE_TOUCHSCREEN = 0x1002;
    public static final int SOURCE_MOUSE = 0x2002;
    public static final int SOURCE_STYLUS = 0x4002;
    public static final int SOURCE_TOUCHPAD = 0x100008;

    /** What is attached, by id. */
    public static final Map<Integer, InputDevice> devices = new TreeMap<>();

    public static final class MotionRange {}

    public boolean virtual, enabled = true, external;
    private final boolean senses;
    private final int sources;

    InputDevice(boolean senses) { this(senses, 0); }

    public InputDevice(int sources) { this(false, sources); }

    private InputDevice(boolean senses, int sources) {
        this.senses = senses;
        this.sources = sources;
    }

    public static int[] getDeviceIds() { return devices.keySet().stream().mapToInt(id -> id).toArray(); }
    public static InputDevice getDevice(int id) { return devices.get(id); }

    public boolean isVirtual() { return virtual; }
    public boolean isEnabled() { return enabled; }
    public boolean isExternal() { return external; }
    public boolean supportsSource(int source) { return (sources & source) == source; }

    /** The range of the pressure, or null on a screen that cannot measure it. */
    public MotionRange getMotionRange(int axis, int source) { return senses ? new MotionRange() : null; }
}

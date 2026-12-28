package android.view;

/** A key of a US keyboard. */
public class KeyEvent {
    public static final int META_SHIFT_ON = 1;
    public static final int META_ALT_ON = 2;
    public static final int META_CTRL_ON = 0x1000;
    public static final int META_META_ON = 0x10000;
    public static final int META_CAPS_LOCK_ON = 0x100000;
    public static final int META_NUM_LOCK_ON = 0x200000;
    public static final int ACTION_DOWN = 0;
    public static final int ACTION_UP = 1;
    public static final int KEYCODE_BACK = 4;
    public static final int KEYCODE_DPAD_UP = 19;
    public static final int KEYCODE_VOLUME_UP = 24;
    public static final int KEYCODE_A = 29;
    public static final int KEYCODE_Z = 54;
    public static final int KEYCODE_SPACE = 62;
    public static final int KEYCODE_ENTER = 66;
    public static final int KEYCODE_DEL = 67;
    private final int action;
    private final int keyCode;
    private final int repeat;
    private final int meta;
    public KeyEvent(int action, int keyCode) { this(action, keyCode, 0, 0); }
    public KeyEvent(int action, int keyCode, int repeat, int meta) {
        this.action = action;
        this.keyCode = keyCode;
        this.repeat = repeat;
        this.meta = meta;
    }
    public int getAction() { return action; }
    public int getKeyCode() { return keyCode; }
    public int getRepeatCount() { return repeat; }
    public int getMetaState() { return meta; }
    public boolean isCanceled() { return false; }
    public boolean hasNoModifiers() { return meta == 0; }
    public boolean isShiftPressed() { return (meta & META_SHIFT_ON) != 0; }
    public boolean isAltPressed() { return (meta & META_ALT_ON) != 0; }
    public boolean isCtrlPressed() { return (meta & META_CTRL_ON) != 0; }
    public boolean isMetaPressed() { return (meta & META_META_ON) != 0; }
    public boolean isCapsLockOn() { return (meta & META_CAPS_LOCK_ON) != 0; }
    public boolean isNumLockOn() { return (meta & META_NUM_LOCK_ON) != 0; }
    public boolean isSystem() { return keyCode == KEYCODE_VOLUME_UP; }
    public int getUnicodeChar() { return getUnicodeChar(meta); }
    public int getUnicodeChar(int meta) {
        if ((meta & ~(META_SHIFT_ON | META_CAPS_LOCK_ON | META_NUM_LOCK_ON)) != 0 || keyCode < KEYCODE_A || keyCode > KEYCODE_Z) return 0;
        return ((meta & (META_SHIFT_ON | META_CAPS_LOCK_ON)) != 0 ? 'A' : 'a') + keyCode - KEYCODE_A;
    }
}

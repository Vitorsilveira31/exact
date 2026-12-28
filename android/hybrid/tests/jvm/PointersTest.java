package exact.android;

import android.app.Activity;
import android.hardware.input.InputManager;
import android.view.InputDevice;
import kotlin.Unit;

final class PointersTest {
    private PointersTest() {}

    private static final int FINGER = 1;
    private static final int MOUSE = 2;

    private static InputDevice device(int sources, boolean external) {
        var device = new InputDevice(sources);
        device.external = external;
        return device;
    }

    private static void expect(String label, int kinds) {
        if (PointersNative.sent != kinds) throw new AssertionError(label + ": " + PointersNative.sent);
    }

    static void run() {
        var input = new InputManager();
        var activity = new Activity();
        var watch = new PointerWatch(input, () -> {
            PointersKt.sendPointers(1, 0);
            return Unit.INSTANCE;
        });
        InputDevice.devices.clear();
        // Some touch screens also say that they are a mouse.
        InputDevice.devices.put(1, device(InputDevice.SOURCE_TOUCHSCREEN | InputDevice.SOURCE_MOUSE, false));
        watch.onActivityStarted(activity);
        expect("a touch screen", FINGER);

        var mouse = device(InputDevice.SOURCE_MOUSE, true);
        InputDevice.devices.put(2, mouse);
        input.listeners.get(0).onInputDeviceAdded(2);
        expect("a mouse beside it", FINGER | MOUSE);
        mouse.enabled = false;
        input.listeners.get(0).onInputDeviceChanged(2);
        expect("a mouse that is off", FINGER);
        mouse.enabled = true;
        mouse.virtual = true;
        input.listeners.get(0).onInputDeviceChanged(2);
        expect("a virtual mouse", FINGER);
        InputDevice.devices.put(2, device(InputDevice.SOURCE_TOUCHPAD, false));
        input.listeners.get(0).onInputDeviceChanged(2);
        expect("a touchpad", FINGER | MOUSE);
        InputDevice.devices.remove(1);
        input.listeners.get(0).onInputDeviceRemoved(1);
        expect("a touchpad alone", MOUSE);

        watch.onActivityStopped(activity);
        if (!input.listeners.isEmpty()) throw new AssertionError("a stopped activity listens");
        InputDevice.devices.clear();
        InputDevice.devices.put(1, device(InputDevice.SOURCE_TOUCHSCREEN, false));
        watch.onActivityStarted(activity);
        expect("what changed meanwhile", FINGER);
        watch.onActivityStopped(activity);
        InputDevice.devices.clear();
        System.out.println("PointersTest passed");
    }
}

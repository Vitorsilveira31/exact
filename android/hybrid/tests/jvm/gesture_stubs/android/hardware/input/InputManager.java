package android.hardware.input;

import java.util.ArrayList;
import java.util.List;

public class InputManager {
    public interface InputDeviceListener {
        void onInputDeviceAdded(int id);
        void onInputDeviceRemoved(int id);
        void onInputDeviceChanged(int id);
    }

    public final List<InputDeviceListener> listeners = new ArrayList<>();

    public void registerInputDeviceListener(InputDeviceListener listener, android.os.Handler handler) { listeners.add(listener); }
    public void unregisterInputDeviceListener(InputDeviceListener listener) { listeners.remove(listener); }
}

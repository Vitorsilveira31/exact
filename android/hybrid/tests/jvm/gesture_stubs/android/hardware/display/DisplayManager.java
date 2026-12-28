package android.hardware.display;

import java.util.ArrayList;
import java.util.List;

public class DisplayManager {
    public interface DisplayListener {
        void onDisplayAdded(int id);
        void onDisplayRemoved(int id);
        void onDisplayChanged(int id);
    }

    public final List<DisplayListener> listeners = new ArrayList<>();

    public void registerDisplayListener(DisplayListener listener, android.os.Handler handler) { listeners.add(listener); }
    public void unregisterDisplayListener(DisplayListener listener) { listeners.remove(listener); }
}

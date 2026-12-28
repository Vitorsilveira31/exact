package android.app;

import android.view.Display;
import android.view.WindowManager;

/** The SDK jar's constructor throws. */
public class Activity extends android.content.Context {
    public Display screen;
    public Application.ActivityLifecycleCallbacks callbacks;

    public WindowManager getWindowManager() {
        return new WindowManager() {
            @Override public Display getDefaultDisplay() { return screen; }
        };
    }

    public void registerActivityLifecycleCallbacks(Application.ActivityLifecycleCallbacks next) { callbacks = next; }
    public void unregisterActivityLifecycleCallbacks(Application.ActivityLifecycleCallbacks old) {
        if (callbacks == old) callbacks = null;
    }
}

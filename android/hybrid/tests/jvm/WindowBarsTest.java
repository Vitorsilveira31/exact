package exact.android;

import android.content.Context;
import android.view.View;
import android.view.Window;
import android.view.WindowInsetsController;
import java.lang.reflect.Proxy;
import kotlin.Unit;

final class WindowBarsTest {
    /** Android 11 reports a forgotten request as 0, the value that asks for light icons. */
    private static final int FORGOTTEN = -1;

    private WindowBarsTest() {}

    private static int afterUpdate(int icons, boolean installed) {
        int[] request = {icons};
        View decor = new View(new Context());
        decor.insetsControllerForTest = (WindowInsetsController) Proxy.newProxyInstance(
                WindowBarsTest.class.getClassLoader(), new Class<?>[]{WindowInsetsController.class},
                (proxy, method, args) -> {
                    int now = Math.max(request[0], 0);
                    switch (method.getName()) {
                        case "getSystemBarsAppearance": return now;
                        case "setSystemBarsAppearance":
                            int flags = (int) args[0], mask = (int) args[1];
                            request[0] = now & ~mask | flags & mask;
                            return null;
                        default: throw new AssertionError(method);
                    }
                });
        Window window = new Window(decor);
        if (installed) window.getDecorView();
        ExactWindowInsetsKt.keepBarIcons(window, () -> {
            request[0] = FORGOTTEN;
            return Unit.INSTANCE;
        });
        return request[0];
    }

    private static void expect(int expected, int actual, String label) {
        if (actual != expected) throw new AssertionError(label + ": expected " + expected + ", got " + actual);
    }

    static void run() {
        int status = WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS;
        int navigation = WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS;
        SdkLevel.at(30, () -> {
            for (int icons : new int[]{0, status, navigation, status | navigation}) {
                expect(icons, afterUpdate(icons, true), "icons after an attribute update");
            }
            expect(FORGOTTEN, afterUpdate(status, false), "update before the decor");
        });
        // Android 12 keeps the request itself.
        SdkLevel.at(31, () -> expect(FORGOTTEN, afterUpdate(status, true), "update on Android 12"));

        for (int level : new int[]{29, 30, 36}) {
            SdkLevel.at(level, () -> {
                Window window = new Window(new View(new Context()));
                ExactWindowInsetsKt.applyEdgeToEdge(window, 0);
                if (window.isNavigationBarContrastEnforced()) {
                    throw new AssertionError("navigation bar contrast on API " + level);
                }
                if (window.forcesDarkButtonsForTest) {
                    throw new AssertionError("dark navigation buttons forced on API " + level);
                }
            });
        }
        DialogBackdropTest.run();
        System.out.println("WindowBarsTest passed");
    }
}

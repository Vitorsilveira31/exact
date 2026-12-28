package dev.exact.c23;

import android.graphics.Bitmap;
import android.view.View;
import org.robolectric.RuntimeEnvironment;
import org.robolectric.shadow.api.Shadow;
import org.robolectric.shadows.ShadowActivity;
import org.robolectric.shadows.ShadowPackageManager;

import static android.Manifest.permission.CAMERA;
import static android.content.pm.PackageManager.PERMISSION_DENIED;
import static dev.exact.c23.ModernFixture.displayed;
import static dev.exact.c23.Widgets.frames;
import static dev.exact.c23.Widgets.render;
import static dev.exact.c23.Widgets.tap;
import static org.junit.Assert.*;

/** Drive Frame's built-in landscape without ever requesting access to a camera. */
final class FrameExercise {
    static void prepare() {
        // Frame checks permission on resume, before the test can reach the preview.
        assertEquals(PERMISSION_DENIED, RuntimeEnvironment.getApplication().checkSelfPermission(CAMERA));
    }

    private static void press(View root, String label) {
        View button = displayed(root, label);
        while (!button.isClickable() && button.getParent() instanceof View)
            button = (View)button.getParent();
        assertTrue(label, button.performClick());
        frames(4);
    }

    static void exercise(Main main, View root, FilesRun.Capture capture) throws Exception {
        Frame finder = main.frame;
        assertNotNull(finder);
        finder.provider = preview -> { throw new AssertionError("Unexpected camera access"); };
        ShadowActivity activity = Shadow.extract(main);
        ShadowPackageManager permissions = Shadow.extract(main.getPackageManager());
        assertEquals(PERMISSION_DENIED, main.checkSelfPermission(CAMERA));
        assertFalse(main.shouldShowRequestPermissionRationale(CAMERA));
        frames(4);
        assertSame(finder, root.findViewWithTag("finder"));
        assertNull(activity.getLastRequestedPermission());
        capture.capture("initial", "Enable camera");

        press(root, "Try sample");
        assertFalse(finder.grid);
        capture.capture("sample", "SAMPLE");
        Bitmap sample = render(finder);
        try {
            assertEquals(0xff92557d, sample.getPixel(sample.getWidth()/2, sample.getHeight()/2));
        } finally {
            sample.recycle();
        }

        tap(root, "grid");
        assertTrue(finder.grid);
        capture.capture("grid", "Grid");

        // Reproduce returning to an already denied permission, with no system dialog.
        permissions.setShouldShowRequestPermissionRationale(CAMERA, true);
        press(root, "Return to camera");
        assertEquals(PERMISSION_DENIED, main.checkSelfPermission(CAMERA));
        assertNull(activity.getLastRequestedPermission());
        displayed(root, "Open Settings");
        capture.capture("denied", "Allow camera access in Settings.");
    }
}

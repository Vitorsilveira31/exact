package dev.exact.c23;

import android.graphics.Bitmap;
import android.graphics.Path;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.concurrent.atomic.AtomicReference;
import org.robolectric.android.controller.ActivityController;
import org.robolectric.shadow.api.Shadow;
import org.robolectric.shadows.ShadowActivity;

import static android.Manifest.permission.CAMERA;
import static android.content.pm.PackageManager.PERMISSION_DENIED;
import static dev.exact.c23.ModernFixture.displayed;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

final class FrameFixture {
    private static void click(View root, String label) {
        View v = displayed(root, label);
        while (!v.isClickable()) v = (View)v.getParent();
        assertTrue(v.performClick());
        frames(4);
    }

    private static final class Lens implements Frame.Camera {
        boolean opened, focused, closed;
        @Override public void start(java.util.function.Consumer<Boolean> result) {
            opened = true;
            result.accept(true);
        }
        @Override public void focus(float x, float y) { focused = true; }
        @Override public Bitmap frame() {
            Bitmap pixels = Bitmap.createBitmap(1200, 1800, Bitmap.Config.ARGB_8888);
            pixels.eraseColor(0xff10afcc);
            return pixels;
        }
        @Override public void close() { closed = true; }
    }

    static void exercise(ActivityController<Main> activity, View root) {
        // Frame rounds the viewfinder corners with quadratic segments. Check
        // both coordinate modes and repeated pairs against the baked cubics.
        Path corners = new Path();
        Svg.pathData(corners, "M3 9Q3 3 9 3q6 0 6 6 0 6 -6 6");
        Path baked = new Path();
        baked.moveTo(3, 9);
        baked.cubicTo(3, 5, 5, 3, 9, 3);
        baked.cubicTo(13, 3, 15, 5, 15, 9);
        baked.cubicTo(15, 13, 13, 15, 9, 15);
        assertArrayEquals(baked.approximate(.1f), corners.approximate(.1f), 0f);

        Main main = activity.get();
        Frame finder = main.frame;
        assertSame(finder, root.findViewWithTag("finder"));
        AtomicReference<String> copied = new AtomicReference<>();
        AtomicBoolean settings = new AtomicBoolean();
        Lens lens = new Lens();
        finder.copy = copied::set;
        finder.settings = () -> settings.set(true);
        finder.provider = preview -> lens;
        frames(4);
        resize((View)root.getParent(), 402, 920);
        assertEquals(dp(root, 366), finder.getWidth());
        assertTrue(finder.getHeight() > dp(root, 400));
        ShadowActivity permissions = Shadow.extract(main);
        assertNull(permissions.getLastRequestedPermission());
        assertFalse(lens.opened);
        click(root, "Enable camera");
        var ask = permissions.getLastRequestedPermission();
        assertArrayEquals(new String[]{CAMERA}, ask.requestedPermissions);
        main.onRequestPermissionsResult(Frame.REQUEST, ask.requestedPermissions, new int[]{PERMISSION_DENIED});
        frames(4);
        displayed(root, "Allow camera access in Settings.");
        click(root, "Open Settings");
        assertTrue(settings.get());
        click(root, "Try sample");
        displayed(root, "SAMPLE");
        assertFalse(lens.opened);
        resize((View)root.getParent(), 402, 920);
        Bitmap scene = render(finder);
        assertEquals(0xff92557d, scene.getPixel(scene.getWidth()/2, scene.getHeight()/2));
        ViewGroup controls = (ViewGroup)root.findViewWithTag("grid").getParent();
        View grid = root.findViewWithTag("grid");
        View timer = root.findViewWithTag("timer");
        assertTrue(grid.getRight() < root.findViewWithTag("shutter").getLeft());
        assertTrue(timer.getLeft() > root.findViewWithTag("shutter").getRight());
        assertEquals(grid.getLeft(), controls.getWidth() - timer.getRight(), 2);
        tap(root, "grid");
        assertTrue(finder.grid);
        tap(root, "timer");
        tap(root, "shutter");
        displayed(root, "CAPTURING");
        assertEquals(3, finder.seconds);
        frames(70);
        assertEquals(2, finder.seconds);
        frames(124);
        assertEquals(0, finder.seconds);
        displayed(root, "COLOR PICKER");
        displayed(root, "Copy #92557D");
        assertNull(copied.get());
        tap(root, "copy");
        assertEquals("#92557D", copied.get());
        displayed(root, "Copied #92557D");
        resize((View)root.getParent(), 402, 920);
        int sunX = Math.round(finder.getWidth() * .5f + finder.getHeight() * (118f / 1200));
        int sunY = Math.round(finder.getHeight() * .27f);
        float density = root.getResources().getDisplayMetrics().density;
        touch(finder, MotionEvent.ACTION_DOWN, Math.round(sunX / density), Math.round(sunY / density));
        touch(finder, MotionEvent.ACTION_UP, Math.round(sunX / density), Math.round(sunY / density));
        displayed(root, "Copy #FF4F27");
        tap(root, "retake");
        displayed(root, "SAMPLE");
        tap(root, "timer");
        permissions.grantPermissions(CAMERA);
        click(root, "Return to camera");
        displayed(root, "LIVE");
        assertTrue(lens.opened);
        finder.performClick();
        assertTrue(lens.focused);
        tap(root, "shutter");
        assertTrue(lens.closed);
        displayed(root, "Copy #10AFCC");
        activity.pause();
        assertEquals(0xff000000, render(finder).getPixel(10, 10));
        activity.resume();
        frames(4);
        displayed(root, "COLOR PICKER");
    }
}

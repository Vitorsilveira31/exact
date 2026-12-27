package dev.exact.c23;

import android.app.Notification;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.Intent;
import android.location.LocationManager;
import android.view.View;
import android.widget.Switch;
import org.robolectric.android.controller.ActivityController;
import org.robolectric.shadow.api.Shadow;
import org.robolectric.shadows.ShadowActivity;
import org.robolectric.shadows.ShadowPendingIntent;

import static android.Manifest.permission.*;
import static android.content.pm.PackageManager.*;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

// Store the OS requests without registering a location or reading a fix.
final class FenceFixture implements Fences.Service {
    private boolean enabled, refuse;
    private int registrations, removals;
    private PendingIntent crossing;

    @Override public boolean available() { return enabled; }

    @Override public void register(double lat, double lon, float radius, PendingIntent target) {
        if (refuse) throw new SecurityException();
        if (registrations++ == 0) {
            assertEquals(37.4434, lat, 0);
            assertEquals(-122.1649, lon, 0);
            assertEquals(200, radius, 0);
        } else assertEquals(150, radius, 0);
        crossing = target;
    }

    @Override public void remove(PendingIntent target) {
        assertEquals(crossing, target);
        removals++;
    }

    void exercise(ActivityController<Main> activity, View root) {
        Main main = activity.get();
        ShadowActivity permissions = Shadow.extract(main);
        assertEquals("status: false unknown", label(root, "status"));
        assertNotNull(root.findViewWithTag("absent"));
        assertNull(root.findViewWithTag("add-one"));
        enabled = true;
        activity.pause().resume();
        assertEquals("status: true prompt", label(root, "status"));
        assertNull(permissions.getLastRequestedPermission());
        Switch watch = root.findViewWithTag("arrive-switch");
        assertFalse(watch.isChecked());
        tap(root, "arrive-switch");
        var ask = permissions.getLastRequestedPermission();
        assertArrayEquals(new String[]{ACCESS_FINE_LOCATION, ACCESS_COARSE_LOCATION}, ask.requestedPermissions);
        assertTrue(Native.fenceToken() > 0);
        permissions.grantPermissions(ACCESS_COARSE_LOCATION, ACCESS_FINE_LOCATION);
        main.onRequestPermissionsResult(Fences.LOCATION, ask.requestedPermissions,
                new int[]{PERMISSION_GRANTED, PERMISSION_GRANTED});
        assertEquals("status: true denied", label(root, "status"));
        assertNotNull(root.findViewWithTag("explain"));
        assertFalse(watch.isChecked());
        assertEquals(0, registrations);
        assertEquals(0, Native.fenceToken());
        permissions.grantPermissions(ACCESS_BACKGROUND_LOCATION);
        activity.pause().resume();
        assertEquals("status: true granted", label(root, "status"));
        refuse = true;
        tap(root, "arrive-switch");
        assertEquals("status: true denied", label(root, "status"));
        assertEquals("fences: 0", label(root, "count"));
        refuse = false;
        activity.pause().resume();
        tap(root, "arrive-switch");
        assertTrue(watch.isChecked());
        assertEquals("fences: 1", label(root, "count"));
        assertArrayEquals(new String[]{POST_NOTIFICATIONS},
                permissions.getLastRequestedPermission().requestedPermissions);
        permissions.grantPermissions(POST_NOTIFICATIONS);
        ShadowPendingIntent pending = Shadow.extract(crossing);
        Intent event = new Intent(pending.getSavedIntent());
        assertEquals(Fences.class.getName(), event.getComponent().getClassName());
        assertEquals("station:pa", event.getData().getLastPathSegment());
        Fences receiver = new Fences();
        receiver.onReceive(main, event.putExtra(LocationManager.KEY_PROXIMITY_ENTERING, true));
        assertTrue(label(root, "heard").startsWith("entered station:pa at "));
        assertEquals("arrivals: 1", label(root, "arrivals"));
        NotificationManager manager = main.getSystemService(NotificationManager.class);
        assertEquals(1, manager.getActiveNotifications().length);
        Notification alert = manager.getActiveNotifications()[0].getNotification();
        assertEquals("Arrived", alert.extras.getString(Notification.EXTRA_TITLE));
        assertEquals("You are near station:pa", alert.extras.getString(Notification.EXTRA_TEXT));
        receiver.onReceive(main, event.putExtra(LocationManager.KEY_PROXIMITY_ENTERING, false));
        assertEquals("left station:pa", label(root, "heard"));
        assertEquals("arrivals: 1", label(root, "arrivals"));
        tap(root, "arrive-switch");
        assertFalse(watch.isChecked());
        assertEquals("fences: 0", label(root, "count"));
        assertEquals(1, removals);
        receiver.onReceive(main, event.putExtra(LocationManager.KEY_PROXIMITY_ENTERING, true));
        assertEquals("arrivals: 1", label(root, "arrivals"));
        for (int j = 0; j < 21; j++) tap(root, "add-one");
        assertEquals("fences: 20", label(root, "count"));
        assertEquals(21, registrations);
        // Actions read the state at entry. Add starts at fence:0.
        var records = main.getSharedPreferences("exact.geofences", Main.MODE_PRIVATE);
        assertTrue(records.contains("watch.fence:0"));
        assertTrue(records.contains("watch.fence:19"));
        assertFalse(records.contains("watch.fence:20"));
    }
}

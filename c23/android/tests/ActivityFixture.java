package dev.exact.c23;

import android.app.Notification;
import android.app.NotificationManager;
import android.view.View;
import org.robolectric.android.controller.ActivityController;
import org.robolectric.shadow.api.Shadow;
import org.robolectric.shadows.ShadowActivity;
import static android.Manifest.permission.POST_NOTIFICATIONS;
import static android.content.pm.PackageManager.PERMISSION_GRANTED;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

final class ActivityFixture {
    private static Notification find(NotificationManager manager, String title) {
        for (var item : manager.getActiveNotifications()) {
            Notification n = item.getNotification();
            if (item.getId() == Activities.ID && title.equals(n.extras.getString(Notification.EXTRA_TITLE))) return n;
        }
        throw new AssertionError("Missing notification " + title);
    }

    private static int count(NotificationManager manager) {
        int n = 0;
        for (var item : manager.getActiveNotifications()) if (item.getId() == Activities.ID) n++;
        return n;
    }

    static void exercise(ActivityController<Main> activity, View root) {
        Main main = activity.get();
        ShadowActivity permissions = Shadow.extract(main);
        NotificationManager manager = main.getSystemService(NotificationManager.class);
        assertEquals("Route home · 0 presses", label(root, "route"));
        assertEquals("ok", label(root, "send"));
        assertNull(permissions.getLastRequestedPermission());
        tap(root, "start-alert");
        assertEquals("refused", label(root, "send"));
        assertEquals(0, count(manager));
        assertNull(permissions.getLastRequestedPermission());
        tap(root, "start-departure");
        assertEquals("sending", label(root, "send"));
        var ask = permissions.getLastRequestedPermission();
        assertArrayEquals(new String[]{POST_NOTIFICATIONS}, ask.requestedPermissions);
        permissions.grantPermissions(POST_NOTIFICATIONS);
        main.onRequestPermissionsResult(Activities.REQUEST, ask.requestedPermissions,
                new int[]{PERMISSION_GRANTED});
        frames(3);
        assertEquals("ok", label(root, "send"));
        assertEquals("departure active", label(root, "activity"));
        Notification first = find(manager, "Departure 1");
        assertTrue((first.flags & Notification.FLAG_ONGOING_EVENT) != 0);
        assertEquals("Platform 2", first.extras.getString(Notification.EXTRA_TEXT));
        assertEquals(25, first.extras.getInt(Notification.EXTRA_PROGRESS));
        assertTrue(first.when > System.currentTimeMillis());
        tap(root, "start-elapsed");
        frames(3);
        Notification second = find(manager, "Attending 2");
        assertTrue(second.extras.getBoolean(Notification.EXTRA_SHOW_CHRONOMETER));
        assertEquals(2, count(manager));
        tap(root, "update-first");
        frames(3);
        Notification delayed = find(manager, "Departure delayed");
        assertEquals(first.getGroup(), delayed.getGroup());
        assertEquals("Platform 3", delayed.extras.getString(Notification.EXTRA_TEXT));
        assertEquals("Delayed by 10 minutes", delayed.tickerText.toString());
        assertEquals(50, delayed.extras.getInt(Notification.EXTRA_PROGRESS));
        tap(root, "end-first-kept");
        frames(3);
        assertEquals("departure ended", label(root, "activity"));
        Notification kept = find(manager, "Arrived");
        assertEquals(0, kept.flags & Notification.FLAG_ONGOING_EVENT);
        assertEquals(4 * 60 * 60 * 1000L, kept.getTimeoutAfter());
        assertEquals(100, kept.extras.getInt(Notification.EXTRA_PROGRESS));
        tap(root, "end-first");
        frames(3);
        assertEquals(1, count(manager));
        assertEquals("departure ended", label(root, "activity"));
        activity.pause().resume();
        assertEquals("departure ended", label(root, "activity"));
        manager.cancel(kept.getGroup(), Activities.ID);
        main.onWindowFocusChanged(true);
        assertNull(root.findViewWithTag("activity"));
        assertEquals(0, manager.getActiveNotifications().length);
    }
}

package dev.exact.c23;

import android.app.Activity;
import android.content.ContentUris;
import android.content.ContentValues;
import android.content.Intent;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.net.Uri;
import android.provider.CalendarContract;
import android.provider.CalendarContract.Calendars;
import android.provider.CalendarContract.Events;
import android.provider.CalendarContract.Instances;
import android.provider.ContactsContract.Contacts;
import android.provider.ContactsContract.CommonDataKinds.Email;
import android.view.View;

import java.time.Instant;
import java.util.concurrent.TimeUnit;
import org.robolectric.android.controller.ActivityController;
import org.robolectric.shadow.api.Shadow;
import org.robolectric.shadows.ShadowActivity;
import static android.Manifest.permission.READ_CONTACTS;
import static android.Manifest.permission.READ_CALENDAR;
import static android.Manifest.permission.WRITE_CALENDAR;
import static android.content.pm.PackageManager.PERMISSION_DENIED;
import static android.content.pm.PackageManager.PERMISSION_GRANTED;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

// Inject the data at the cursor boundary. Nothing reads or changes a user's stores.
final class PeopleFixture extends People.Store {
    private static final long BEGIN = Instant.parse("2026-09-16T08:00:00Z").toEpochMilli();
    private static final long END = BEGIN + 1800000;
    private static final Uri CHOICE = ContentUris.withAppendedId(Email.CONTENT_URI, 47);
    private volatile boolean many;
    private volatile String person = "João Silva", bad;
    private volatile ContentValues written;
    private volatile int reads, writes;

    PeopleFixture() { super(null); }

    @Override Cursor query(Uri uri, String[] columns, String order) {
        reads++;
        MatrixCursor out = new MatrixCursor(columns);
        if (uri.equals(Contacts.CONTENT_URI)) {
            out.addRow(new Object[]{person});
            out.addRow(new Object[]{null});
            out.addRow(new Object[]{"王"});
            if (many) for (int i = 0; i < 110; i++) out.addRow(new Object[]{"A long contact number " + i});
        } else if (uri.equals(CHOICE)) out.addRow(new Object[]{"Ana 💡"});
        else if (uri.equals(Calendars.CONTENT_URI)) {
            if (columns.length == 1) {
                out.addRow(new Object[]{"Casa"});
                out.addRow(new Object[]{"Trabalho"});
            } else {
                out.addRow(new Object[]{7, 1, 1, Calendars.CAL_ACCESS_READ});
                out.addRow(new Object[]{8, 0, 1, Calendars.CAL_ACCESS_CONTRIBUTOR});
                out.addRow(new Object[]{9, 1, 1, Calendars.CAL_ACCESS_CONTRIBUTOR});
            }
        } else if (uri.toString().startsWith(Instances.CONTENT_URI.toString())) {
            if (!uri.toString().endsWith("/1788134400000/1793577600000")) bad = "wrong instance range " + uri;
            out.addRow(new Object[]{1788134400000L, 1788220800000L, 0, "Before"});
            out.addRow(new Object[]{BEGIN, END, 0, "Reunião"});
            out.addRow(new Object[]{BEGIN + 86400000, END + 86400000, 1, "Viagem"});
            out.addRow(new Object[]{1793491200000L, 1793491200000L, 0, "After"});
        } else bad = "unrecognized URI " + uri;
        return out;
    }

    @Override Uri insert(ContentValues values) {
        writes++;
        written = values;
        return ContentUris.withAppendedId(Events.CONTENT_URI, 101);
    }

    private void settled() throws Exception {
        long timeout = System.nanoTime() + TimeUnit.SECONDS.toNanos(15);
        do {
            frames(2);
            assertNull(bad);
            boolean done = true;
            for (int i = 0; i < Native.serviceCount(); i++)
                if (Native.serviceToken(i) > 0) done = false;
            if (done) return;
            Thread.sleep(5);
        } while (System.nanoTime() < timeout);
        fail("Provider requests did not settle");
    }

    // Dispatch through Activity so the framework clears its in-flight
    // permission flag before Save requests write access.
    private void answer(ShadowActivity shadow, String[] permissions, int... results) {
        Intent reply = new Intent().putExtra("android.content.pm.extra.REQUEST_PERMISSIONS_NAMES", permissions)
                .putExtra("android.content.pm.extra.REQUEST_PERMISSIONS_RESULTS", results);
        shadow.internalCallDispatchActivityResult("@android:requestPermissions:", People.REQUEST,
                Activity.RESULT_OK, reply);
    }

    void exercise(ActivityController<Main> activity, View root) throws Exception {
        Main main = activity.get();
        ShadowActivity shadow = Shadow.extract(main);
        assertEquals(9, Native.serviceCount());
        var request = shadow.getLastRequestedPermission();
        assertArrayEquals(new String[]{READ_CONTACTS, READ_CALENDAR}, request.requestedPermissions);
        frames(3);
        assertEquals("prompt none", label(root, "calendar-status"));
        assertEquals(0, reads);
        answer(shadow, request.requestedPermissions, PERMISSION_DENIED, PERMISSION_DENIED);
        settled();
        assertEquals("denied none", label(root, "contacts-status"));
        assertEquals("denied none", label(root, "calendar-status"));
        tap(root, "raise");
        tap(root, "save");
        settled();
        assertEquals(0, reads);
        assertEquals(0, writes);

        activity.pause();
        shadow.grantPermissions(READ_CONTACTS, READ_CALENDAR);
        activity.resume();
        settled();
        assertEquals("granted full", label(root, "contacts-status"));
        assertEquals("granted full", label(root, "calendar-status"));
        assertEquals("João Silva, -, 王", label(root, "contacts"));
        assertEquals("Casa, Trabalho", label(root, "calendars"));
        assertEquals("Reunião, Viagem", label(root, "events"));
        assertEquals("none", label(root, "chosen"));
        person = "Maria";
        many = true;
        main.getContentResolver().notifyChange(Contacts.CONTENT_URI, null);
        frames(10);
        settled();
        String contacts = label(root, "contacts");
        assertTrue(contacts, contacts.startsWith("Maria, -, 王") && contacts.endsWith("contact number 96"));
        assertEquals(100, contacts.split(", ").length);

        tap(root, "pick");
        Intent pick = shadow.getNextStartedActivityForResult().intent;
        assertEquals(Intent.ACTION_PICK, pick.getAction());
        assertEquals(Email.CONTENT_TYPE, pick.getType());
        main.onActivityResult(People.PICK, Activity.RESULT_OK, new Intent().setData(CHOICE));
        settled();
        assertEquals("Ana 💡", label(root, "chosen"));
        tap(root, "pick");
        assertNotNull(shadow.getNextStartedActivityForResult());
        main.onActivityResult(People.PICK, Activity.RESULT_CANCELED, null);
        settled();
        assertEquals("", label(root, "chosen"));

        tap(root, "edit");
        Intent edit = shadow.getNextStartedActivityForResult().intent;
        assertEquals(Intent.ACTION_INSERT, edit.getAction());
        assertEquals(Events.CONTENT_URI, edit.getData());
        assertEquals(BEGIN, edit.getLongExtra(CalendarContract.EXTRA_EVENT_BEGIN_TIME, 0));
        assertEquals(END, edit.getLongExtra(CalendarContract.EXTRA_EVENT_END_TIME, 0));
        assertEquals("UTC", edit.getStringExtra(Events.EVENT_TIMEZONE));
        main.onActivityResult(People.EDIT, Activity.RESULT_CANCELED, null);
        settled();
        assertEquals("unknown", label(root, "edited"));
        tap(root, "edit");
        assertNotNull(shadow.getNextStartedActivityForResult());
        main.onActivityResult(People.EDIT, Activity.RESULT_OK, null);
        settled();
        assertEquals("saved", label(root, "edited"));
        assertEquals(0, writes);

        tap(root, "save");
        request = shadow.getLastRequestedPermission();
        assertArrayEquals(new String[]{WRITE_CALENDAR}, request.requestedPermissions);
        assertNull(written);
        shadow.grantPermissions(WRITE_CALENDAR);
        answer(shadow, request.requestedPermissions, PERMISSION_GRANTED);
        settled();
        assertEquals(1, writes);
        assertEquals("Fixture event UTC", label(root, "saved"));
        assertEquals(9, written.getAsLong(Events.CALENDAR_ID).longValue());
        assertEquals(BEGIN, written.getAsLong(Events.DTSTART).longValue());
        assertEquals(END, written.getAsLong(Events.DTEND).longValue());
        assertEquals("Written by the fixture.", written.getAsString(Events.DESCRIPTION));
        activity.pause();
        shadow.denyPermissions(READ_CONTACTS, READ_CALENDAR);
        activity.resume();
        settled();
        assertEquals("", label(root, "contacts"));
        assertEquals("", label(root, "events"));
        assertEquals("", label(root, "calendars"));
        assertEquals(1, writes);
    }
}

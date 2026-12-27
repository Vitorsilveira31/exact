package dev.exact.c23;

import android.app.Activity;
import android.content.ContentResolver;
import android.content.ContentUris;
import android.content.ContentValues;
import android.content.Intent;
import android.content.SharedPreferences;
import android.database.ContentObserver;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.provider.CalendarContract;
import android.provider.CalendarContract.Calendars;
import android.provider.CalendarContract.Events;
import android.provider.CalendarContract.Instances;
import android.provider.ContactsContract.Contacts;
import android.provider.ContactsContract.CommonDataKinds.Email;

import java.nio.charset.StandardCharsets;
import java.time.Duration;
import java.time.Instant;
import java.time.LocalDateTime;
import java.time.ZoneId;
import java.time.ZoneOffset;
import java.util.HashSet;
import java.util.LinkedHashSet;
import java.util.Set;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;
import static android.Manifest.permission.READ_CALENDAR;
import static android.Manifest.permission.READ_CONTACTS;
import static android.Manifest.permission.WRITE_CALENDAR;
import static android.content.pm.PackageManager.PERMISSION_GRANTED;

// Project only the contact names and titles consumed by the Contract.
// All provider I/O runs on a worker. Only the main thread accesses C.
final class People {
    static final int REQUEST = 460, PICK = 461, EDIT = 462;

    static class Store {
        private final ContentResolver resolver;
        Store(ContentResolver resolver) { this.resolver = resolver; }
        Cursor query(Uri uri, String[] columns, String order) {
            return resolver.query(uri, columns, null, null, order);
        }
        Uri insert(ContentValues values) { return resolver.insert(Events.CONTENT_URI, values); }
    }

    private final Main main;
    private final Runnable refresh;
    private final ContentResolver resolver;
    private final Store store;
    private final SharedPreferences history;
    private final Handler ui = new Handler(Looper.getMainLooper());
    private final ExecutorService worker = Executors.newSingleThreadExecutor();
    private final int count = Native.serviceCount();
    private final String[] names = new String[count];
    private final int[] pending = new int[count];
    private final Set<String> attempted = new HashSet<>();
    private boolean resumed, destroyed, asking, contactsChanged, calendarsChanged;
    private int sheet, sheetSlot, sheetToken;

    // Keep a write associated with its C token across Activity recreation.
    // The worker takes only the application resolver and a JSON snapshot.
    private static int saving;
    private static CompletableFuture<byte[]> write;

    People(Main main, Runnable refresh, Store store, Bundle saved) {
        this.main = main;
        this.refresh = refresh;
        resolver = main.getApplicationContext().getContentResolver();
        this.store = store == null ? new Store(resolver) : store;
        history = main.getSharedPreferences("exact.permissions", Activity.MODE_PRIVATE);
        for (int i = 0; i < count; i++) names[i] = Native.decode(Native.serviceName(i));
        if (saved != null) {
            sheet = saved.getInt("people.sheet");
            sheetSlot = saved.getInt("people.slot");
            sheetToken = saved.getInt("people.token");
            if (sheet != 0 && Native.serviceToken(sheetSlot) == sheetToken) pending[sheetSlot] = sheetToken;
            else sheet = 0;
            asking = saved.getBoolean("people.asking");
            String[] tried = saved.getStringArray("people.attempts");
            if (tried != null) java.util.Collections.addAll(attempted, tried);
        }
    }

    void save(Bundle state) {
        state.putInt("people.sheet", sheet);
        state.putInt("people.slot", sheetSlot);
        state.putInt("people.token", sheetToken);
        state.putBoolean("people.asking", asking);
        state.putStringArray("people.attempts", attempted.toArray(new String[0]));
    }

    private final Runnable publishChanges = () -> {
        if (!resumed) return;
        reload(contactsChanged, calendarsChanged);
        contactsChanged = calendarsChanged = false;
    };
    private ContentObserver observer(boolean contacts) {
        return new ContentObserver(ui) {
            @Override public void onChange(boolean selfChange) {
                if (!resumed) return;
                if (contacts) contactsChanged = true;
                else calendarsChanged = true;
                ui.removeCallbacks(publishChanges);
                ui.postDelayed(publishChanges, 100);
            }
        };
    }
    private final ContentObserver contacts = observer(true), calendars = observer(false);

    private void observe() {
        resolver.unregisterContentObserver(contacts);
        resolver.unregisterContentObserver(calendars);
        try {
            if (has(READ_CONTACTS)) resolver.registerContentObserver(Contacts.CONTENT_URI, true, contacts);
            if (has(READ_CALENDAR)) {
                resolver.registerContentObserver(Calendars.CONTENT_URI, true, calendars);
                resolver.registerContentObserver(Events.CONTENT_URI, true, calendars);
            }
        } catch (SecurityException ignored) { /* Grants can change between calls. */ }
    }

    void resume() {
        resumed = true;
        observe();
        reload(true, true);
    }

    void pause() {
        resumed = false;
        ui.removeCallbacks(publishChanges);
        resolver.unregisterContentObserver(contacts);
        resolver.unregisterContentObserver(calendars);
    }

    void destroy() {
        pause();
        destroyed = true;
        worker.shutdown();
    }

    private void reload(boolean people, boolean dates) {
        for (int i = 0; i < count; i++) {
            boolean contact = names[i].equals("contactsStatus") || names[i].equals("queryContacts");
            if (contact ? people : dates) Native.serviceRefresh(i); // C ignores mutations.
        }
        sync();
    }

    private boolean has(String permission) {
        if (main.checkSelfPermission(permission) != PERMISSION_GRANTED) return false;
        if (history.contains(permission)) history.edit().remove(permission).apply();
        return true;
    }

    private String status(String permission) {
        boolean allowed = has(permission);
        String state = allowed ? "granted" : history.getBoolean(permission, false) ? "denied" : "prompt";
        return "{\"state\":\"" + state + "\",\"access\":\"" + (allowed ? "full" : "none") + "\"}";
    }

    void answered(String[] names) {
        if (!asking) return;
        asking = false;
        for (String p : names)
            if (!has(p) && !main.shouldShowRequestPermissionRationale(p))
                history.edit().putBoolean(p, true).apply();
        if (resumed) {
            observe();
            reload(true, true);
        }
    }

    void sync() {
        if (!resumed || destroyed || asking) return;
        Set<String> ask = new LinkedHashSet<>();
        for (int i = 0; i < count; i++) {
            int token = Native.serviceToken(i);
            if (token <= 0 || pending[i] != 0) continue;
            String name = names[i];
            String privilege = name.equals("queryContacts") ? READ_CONTACTS
                    : name.equals("calendars") || name.equals("calendarEvents") || name.equals("saveEvent")
                    ? READ_CALENDAR : null;
            if (privilege != null && !has(privilege)) {
                if (!attempted.contains(privilege) && !history.getBoolean(privilege, false)) {
                    ask.add(privilege);
                    continue;
                }
                finishLater(i, token, null);
                continue;
            }
            if (name.equals("saveEvent") && !has(WRITE_CALENDAR)) {
                if (!attempted.contains(WRITE_CALENDAR) && !history.getBoolean(WRITE_CALENDAR, false)) {
                    ask.add(WRITE_CALENDAR);
                    continue;
                }
                finishLater(i, token, null);
                continue;
            }
            String args = Native.decode(Native.serviceArgs(i));
            switch (name) {
                case "contactsStatus": finishLater(i, token, status(READ_CONTACTS)); break;
                case "calendarStatus":
                case "requestFullCalendarAccess": finishLater(i, token, status(READ_CALENDAR)); break;
                case "selectContacts":
                case "showEventEditor":
                    if (sheet == 0) present(i, token, name, args);
                    break;
                default: submit(i, token, name, args, null);
            }
        }
        if (!ask.isEmpty() && sheet == 0) {
            attempted.addAll(ask);
            asking = true;
            main.requestPermissions(ask.toArray(new String[0]), REQUEST);
        }
    }

    private void finishLater(int slot, int token, String json) {
        pending[slot] = token;
        ui.post(() -> finish(slot, token, json == null ? null : json.getBytes(StandardCharsets.UTF_8)));
    }

    private void finish(int slot, int token, byte[] bytes) {
        if (destroyed) return;
        pending[slot] = 0;
        if (token == saving) {
            saving = 0;
            write = null;
        }
        if (Native.serviceToken(slot) == token) {
            if (names[slot].equals("queryContacts") && !has(READ_CONTACTS)) bytes = null;
            if ((names[slot].equals("calendars") || names[slot].equals("calendarEvents")) && !has(READ_CALENDAR))
                bytes = null;
            if (Native.serviceReply(slot, token, bytes) == 0 && Native.serviceToken(slot) == token)
                Native.serviceReply(slot, token, null);
            refresh.run();
        } else sync();
    }

    private void present(int slot, int token, String name, String args) {
        try {
            boolean pick = name.equals("selectContacts");
            Intent intent = pick ? new Intent(Intent.ACTION_PICK).setType(Email.CONTENT_TYPE)
                    : editor(values(new JSONObject(args).getJSONObject("event")));
            sheet = pick ? PICK : EDIT;
            sheetSlot = slot;
            sheetToken = pending[slot] = token;
            main.startActivityForResult(intent, sheet);
        } catch (RuntimeException | JSONException e) {
            sheet = 0;
            finishLater(slot, token, null);
        }
    }

    void result(int request, int code, Intent data) {
        if (sheet == 0 || sheet != request) return;
        sheet = 0;
        boolean ok = code == Activity.RESULT_OK;
        if (request == EDIT) finishLater(sheetSlot, sheetToken, ok ? "{\"action\":\"saved\"}" : "{\"action\":\"unknown\"}");
        else if (!ok || data == null || data.getData() == null)
            finishLater(sheetSlot, sheetToken, "{\"contacts\":[]}");
        else {
            Uri picked = data.getData();
            if (!ContentResolver.SCHEME_CONTENT.equals(picked.getScheme())
                    || !Contacts.CONTENT_URI.getAuthority().equals(picked.getAuthority()))
                finishLater(sheetSlot, sheetToken, null);
            else submit(sheetSlot, sheetToken, "selectContacts", "{}", picked);
        }
    }

    private void submit(int slot, int token, String name, String args, Uri picked) {
        pending[slot] = token;
        Store db = store;
        CompletableFuture<byte[]> future;
        if (name.equals("saveEvent") && token == saving) future = write;
        else {
            future = CompletableFuture.supplyAsync(() -> {
                try {
                    JSONObject response = run(db, name, new JSONObject(args), picked);
                    return response == null ? null : response.toString().getBytes(StandardCharsets.UTF_8);
                } catch (RuntimeException | JSONException e) {
                    return null;
                }
            }, worker);
            if (name.equals("saveEvent")) {
                saving = token;
                write = future;
            }
        }
        future.whenComplete((bytes, error) -> ui.post(() -> finish(slot, token, bytes)));
    }

    private static JSONObject run(Store db, String name, JSONObject args, Uri picked) throws JSONException {
        switch (name) {
            case "selectContacts":
            case "queryContacts": {
                Page page = new Page();
                try (Cursor c = db.query(picked == null ? Contacts.CONTENT_URI : picked,
                        new String[]{Contacts.DISPLAY_NAME_PRIMARY}, picked == null
                        ? Contacts.SORT_KEY_PRIMARY + ", " + Contacts._ID : null)) {
                    int limit = picked != null ? 1 : 100;
                    while (c != null && page.size() < limit && c.moveToNext()) {
                        JSONObject row = new JSONObject();
                        if (!c.isNull(0)) row.put("name", new JSONArray().put(c.getString(0)));
                        if (!page.add(row)) break;
                    }
                }
                return page.json("contacts");
            }
            case "calendars": {
                Page page = new Page();
                try (Cursor c = db.query(Calendars.CONTENT_URI, new String[]{Calendars.CALENDAR_DISPLAY_NAME}, null)) {
                    while (c != null && c.moveToNext() && page.size() < 500)
                        if (!page.add(new JSONObject().put("title", c.getString(0)))) break;
                }
                return page.json("calendars");
            }
            case "calendarEvents": {
                long start = args.getLong("start"), end = args.getLong("end");
                Uri.Builder uri = Instances.CONTENT_URI.buildUpon();
                ContentUris.appendId(uri, start - 86400000);
                ContentUris.appendId(uri, end + 86400000);
                Page page = new Page();
                String[] fields = {Instances.BEGIN, Instances.END, Instances.ALL_DAY, Instances.TITLE};
                try (Cursor c = db.query(uri.build(), fields, Instances.BEGIN + ", " + Instances.END + ", " + Instances.EVENT_ID)) {
                    while (c != null && page.size() < 500 && c.moveToNext()) {
                        long begin = c.getLong(0), finish = c.getLong(1);
                        if (c.getInt(2) == 1) {
                            begin = localDay(begin);
                            finish = localDay(finish);
                        }
                        if (begin < end && (finish > start || (finish == begin && begin >= start)))
                            if (!page.add(new JSONObject().put("title", c.getString(3)))) break;
                    }
                }
                return page.json("events");
            }
            case "saveEvent": {
                JSONObject event = args.getJSONObject("event");
                if (!event.isNull("id") || !event.isNull("recurrenceId")) return null;
                ContentValues insert = values(event);
                String[] columns = {Calendars._ID, Calendars.VISIBLE, Calendars.IS_PRIMARY, Calendars.CALENDAR_ACCESS_LEVEL};
                try (Cursor c = db.query(Calendars.CONTENT_URI, columns, null)) {
                    while (c != null && c.moveToNext()) {
                        if (c.getInt(1) != 1 || c.getInt(2) != 1 || c.getInt(3) < Calendars.CAL_ACCESS_CONTRIBUTOR) continue;
                        insert.put(Events.CALENDAR_ID, c.getLong(0));
                        Uri saved = db.insert(insert);
                        if (saved == null) return null;
                        return event.put("id", saved.getLastPathSegment())
                                .put("calendarId", c.getString(0)).put("utcStart", insert.getAsLong(Events.DTSTART))
                                .put("utcEnd", insert.getAsLong(Events.DTEND));
                    }
                }
                return null;
            }
            default: return null;
        }
    }

    private static long localDay(long ms) {
        return Instant.ofEpochMilli(ms).atZone(ZoneOffset.UTC).toLocalDate()
                .atStartOfDay(ZoneId.systemDefault()).toInstant().toEpochMilli();
    }

    private static class Page {
        private final JSONArray array = new JSONArray();
        private int remaining = Native.MAX_RESPONSE - 32;
        int size() { return array.length(); }
        boolean add(JSONObject item) {
            remaining -= item.toString().getBytes(StandardCharsets.UTF_8).length + 1;
            if (remaining < 0) return false;
            array.put(item);
            return true;
        }
        JSONObject json(String key) throws JSONException { return new JSONObject().put(key, array); }
    }

    private static ContentValues values(JSONObject event) throws JSONException {
        String zone = event.getString("timeZone");
        Instant start = LocalDateTime.parse(event.getString("start")).atZone(ZoneId.of(zone)).toInstant();
        Instant end = start.plus(Duration.parse(event.getString("duration")));
        ContentValues v = new ContentValues();
        v.put(Events.TITLE, event.getString("title"));
        v.put(Events.DTSTART, start.toEpochMilli());
        v.put(Events.DTEND, end.toEpochMilli());
        v.put(Events.EVENT_TIMEZONE, zone);
        v.put(Events.ALL_DAY, 0);
        v.put(Events.DESCRIPTION, event.getString("description"));
        v.put(Events.AVAILABILITY, Events.AVAILABILITY_BUSY);
        v.put(Events.STATUS, Events.STATUS_CONFIRMED);
        return v;
    }

    private static Intent editor(ContentValues v) {
        return new Intent(Intent.ACTION_INSERT, Events.CONTENT_URI)
                .putExtra(CalendarContract.EXTRA_EVENT_BEGIN_TIME, v.getAsLong(Events.DTSTART).longValue())
                .putExtra(CalendarContract.EXTRA_EVENT_END_TIME, v.getAsLong(Events.DTEND).longValue())
                .putExtra(CalendarContract.EXTRA_EVENT_ALL_DAY, false)
                .putExtra(Events.TITLE, v.getAsString(Events.TITLE))
                .putExtra(Events.DESCRIPTION, v.getAsString(Events.DESCRIPTION))
                .putExtra(Events.AVAILABILITY, v.getAsInteger(Events.AVAILABILITY).intValue())
                .putExtra(Events.EVENT_TIMEZONE, v.getAsString(Events.EVENT_TIMEZONE));
    }
}

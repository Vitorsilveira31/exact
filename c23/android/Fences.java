package dev.exact.c23;

import android.app.Activity;
import android.app.AlertDialog;
import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.location.LocationManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.provider.Settings;
import java.lang.ref.WeakReference;
import java.nio.charset.StandardCharsets;

import static android.Manifest.permission.ACCESS_BACKGROUND_LOCATION;
import static android.Manifest.permission.ACCESS_COARSE_LOCATION;
import static android.Manifest.permission.ACCESS_FINE_LOCATION;
import static android.Manifest.permission.POST_NOTIFICATIONS;
import static android.content.pm.PackageManager.PERMISSION_GRANTED;
import static dev.exact.c23.Native.decode;

// The receiver is explicit, private and declared only for Contracts using
// geofences. PendingIntent identity includes the name, so removal revokes
// just one watch. The manager supplies KEY_PROXIMITY_ENTERING at delivery.
public final class Fences extends BroadcastReceiver {
    private static final String ACTION = "dev.exact.c23.CROSSING";
    private static final String CHANNEL = "exact.geofences";
    private static final String REGION = "watch.";
    private static final String ASKING = "exact.fence.asking";
    static final int LOCATION = 0x4559, ALERTS = 0x455a;
    private static WeakReference<Controller> owner = new WeakReference<>(null);

    interface Service {
        boolean available();
        void register(double latitude, double longitude, float radius, PendingIntent target);
        void remove(PendingIntent target);
    }

    @SuppressWarnings("deprecation") // Proximity alerts are the framework geofencing API.
    private static final class Platform implements Service {
        final LocationManager manager;
        Platform(Context context) { manager = context.getSystemService(LocationManager.class); }

        @Override public boolean available() { return manager != null && manager.isLocationEnabled(); }

        @Override public void register(double lat, double lon, float radius, PendingIntent target) {
            manager.addProximityAlert(lat, lon, radius, -1, target);
        }

        @Override public void remove(PendingIntent target) { manager.removeProximityAlert(target); }
    }

    private static SharedPreferences store(Context context) {
        return context.getSharedPreferences(CHANNEL, Context.MODE_PRIVATE);
    }

    private static boolean has(Context context, String name) {
        return context.checkSelfPermission(name) == PERMISSION_GRANTED;
    }

    private static boolean granted(Context context) {
        return has(context, ACCESS_FINE_LOCATION) && has(context, ACCESS_BACKGROUND_LOCATION);
    }

    private static void restore(String name, String record) {
        if (record == null) return;
        String[] fields = record.split(",");
        if (fields.length != 3) return;
        try {
            Native.fenceRestore(name.getBytes(StandardCharsets.UTF_8), Double.parseDouble(fields[0]),
                    Double.parseDouble(fields[1]), Double.parseDouble(fields[2]));
        } catch (NumberFormatException ignored) {}
    }

    private static void notifyArrival(Context context, String name) {
        String title = decode(Native.notificationTitle()), body = decode(Native.notificationBody());
        Native.notificationDone();
        if (title.isEmpty() || Build.VERSION.SDK_INT >= 33 && !has(context, POST_NOTIFICATIONS)) return;
        NotificationManager manager = context.getSystemService(NotificationManager.class);
        if (manager == null || !manager.areNotificationsEnabled()) return;
        try {
            manager.createNotificationChannel(new NotificationChannel(CHANNEL, "Arrivals",
                    NotificationManager.IMPORTANCE_DEFAULT));
            PendingIntent next = PendingIntent.getActivity(context, 0, new Intent(context, Main.class),
                    PendingIntent.FLAG_IMMUTABLE);
            Notification alert = new Notification.Builder(context, CHANNEL)
                    .setSmallIcon(android.R.drawable.ic_menu_mylocation)
                    .setContentTitle(title).setContentText(body).setContentIntent(next).setAutoCancel(true).build();
            manager.notify(CHANNEL + "." + name, 1, alert);
        } catch (SecurityException ignored) {
            // Permission can lapse between checking and posting.
        }
    }

    @Override public void onReceive(Context context, Intent intent) {
        if (!ACTION.equals(intent.getAction()) || !intent.hasExtra(LocationManager.KEY_PROXIMITY_ENTERING)
                || !granted(context) || Native.fenceToken() < 0) return;
        Uri uri = intent.getData();
        if (uri == null || !"exact".equals(uri.getScheme()) || !"fence".equals(uri.getAuthority())) return;
        String name = uri.getLastPathSegment();
        if (name == null) return;
        String record = store(context).getString(REGION + name, null);
        if (record == null) return;
        Controller current = owner.get();
        // A region may wake the process before any Activity exists.
        if (current == null) restore(name, record);
        boolean inside = intent.getBooleanExtra(LocationManager.KEY_PROXIMITY_ENTERING, false);
        if (Native.fenceEvent(name.getBytes(StandardCharsets.UTF_8), inside ? 1 : 0,
                System.currentTimeMillis()) == 0) return;
        notifyArrival(context, name);
        if (current != null && current.resumed) current.refresh.run();
    }

    static final class Controller {
        private final Activity activity;
        private final Runnable refresh;
        private final Service service;
        private final SharedPreferences records;
        private boolean resumed, asking;
        private AlertDialog settings;

        Controller(Activity activity, Runnable refresh, Service service, Bundle saved) {
            this.activity = activity;
            this.refresh = refresh;
            this.service = service == null ? new Platform(activity) : service;
            records = store(activity);
            asking = saved != null && saved.getBoolean(ASKING) && Native.fenceToken() > 0;
            owner = new WeakReference<>(this);
            for (var entry : records.getAll().entrySet()) {
                if (entry.getKey().startsWith(REGION) && entry.getValue() instanceof String)
                    restore(entry.getKey().substring(REGION.length()), (String) entry.getValue());
            }
            status();
        }

        private void status() {
            boolean available = service.available();
            boolean denied = records.getBoolean("asked", false) || has(activity, ACCESS_FINE_LOCATION);
            int state = !available ? 0 : granted(activity) ? 2 : denied ? 3 : 1;
            Native.fenceStatus(available ? 1 : 0, state);
        }

        void save(Bundle state) { state.putBoolean(ASKING, asking); }
        void pause() { resumed = false; }

        void resume() {
            resumed = true;
            status();
            if (asking) answered(LOCATION);
            else refresh.run();
        }

        void destroy() {
            resumed = false;
            if (owner.get() == this) owner.clear();
            if (settings != null) settings.dismiss();
        }

        void answered(int request) {
            if (request != LOCATION || !asking) return;
            asking = false;
            status();
            int token = Native.fenceToken();
            if (!granted(activity) && token > 0) Native.fenceAck(token, 0);
            refresh.run();
        }

        private void explain() {
            if (settings != null && settings.isShowing()) return;
            settings = new AlertDialog.Builder(activity).setMessage(
                    "Allow location all the time in Settings to use this")
                    .setNegativeButton(android.R.string.cancel, null)
                    .setPositiveButton("Settings", (dialog, which) -> {
                        Intent details = new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS,
                                Uri.fromParts("package", activity.getPackageName(), null));
                        if (details.resolveActivity(activity.getPackageManager()) != null)
                            activity.startActivity(details);
                    }).show();
        }

        void sync() {
            int token = Native.fenceToken();
            if (!resumed || asking || token <= 0) return;
            boolean remove = Native.fenceRemove() != 0;
            if (!remove && !granted(activity)) {
                if (!has(activity, ACCESS_FINE_LOCATION) && !records.getBoolean("asked", false)) {
                    asking = true;
                    records.edit().putBoolean("asked", true).apply();
                    activity.requestPermissions(new String[]{ACCESS_FINE_LOCATION, ACCESS_COARSE_LOCATION}, LOCATION);
                    return;
                }
                Native.fenceStatus(1, 3);
                Native.fenceAck(token, 0);
                refresh.run();
                explain();
                return;
            }
            String name = decode(Native.fenceName());
            Uri uri = new Uri.Builder().scheme("exact").authority("fence").appendPath(name).build();
            Intent crossing = new Intent(activity, Fences.class).setAction(ACTION).setData(uri);
            int flags = PendingIntent.FLAG_UPDATE_CURRENT;
            if (Build.VERSION.SDK_INT >= 31) flags |= PendingIntent.FLAG_MUTABLE;
            PendingIntent target = PendingIntent.getBroadcast(activity, 0, crossing, flags);
            boolean ok = false;
            try {
                if (remove) {
                    service.remove(target);
                    target.cancel();
                    records.edit().remove(REGION + name).apply();
                    ok = true;
                } else if (service.available()) {
                    double lat = Native.fenceLatitude(), lon = Native.fenceLongitude(), radius = Native.fenceRadius();
                    service.register(lat, lon, (float) radius, target);
                    records.edit().putString(REGION + name, lat + "," + lon + "," + radius).apply();
                    ok = true;
                }
            } catch (SecurityException denied) {
                Native.fenceStatus(1, 3);
            } catch (IllegalArgumentException | UnsupportedOperationException unavailable) {
                Native.fenceStatus(0, 0);
            }
            Native.fenceAck(token, ok ? 1 : 0);
            refresh.run();
            if (ok && !remove && Build.VERSION.SDK_INT >= 33 && !has(activity, POST_NOTIFICATIONS)
                    && !records.getBoolean("alerts", false)) {
                records.edit().putBoolean("alerts", true).apply();
                activity.requestPermissions(new String[]{POST_NOTIFICATIONS}, ALERTS);
            }
        }
    }
}

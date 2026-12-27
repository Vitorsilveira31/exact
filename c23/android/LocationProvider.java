package dev.exact.c23;

import android.app.Activity;
import android.content.Context;
import android.content.SharedPreferences;
import android.location.Location;
import android.location.LocationManager;
import android.location.LocationRequest;
import android.os.Build;
import android.os.Bundle;
import android.os.CancellationSignal;

import static android.Manifest.permission.ACCESS_COARSE_LOCATION;
import static android.Manifest.permission.ACCESS_FINE_LOCATION;
import static android.content.pm.PackageManager.PERMISSION_GRANTED;

// Foreground one-shot binding from packages/geolocation/android/Geolocation.kt.
// Only the consuming Contract creates this adapter. A status read never asks
// for permission or a position. A positive request token comes from Locate.
final class LocationProvider {
    static final int REQUEST = 0x4558;
    private static final int PROMPT = 1, GRANTED = 2, DENIED = 3;
    private static final String ASKING = "exact.geolocation.asking";
    private static final String UNAVAILABLE = "POSITION_UNAVAILABLE";
    private static final String REFUSED = "PERMISSION_DENIED";
    private static final String[] PERMISSIONS = {ACCESS_FINE_LOCATION, ACCESS_COARSE_LOCATION};

    private final Activity activity;
    private final Runnable refresh;
    private final LocationManager manager;
    private final SharedPreferences history;
    private boolean asking, resumed, destroyed;
    private int active;
    private CancellationSignal request;

    LocationProvider(Activity activity, Runnable refresh, Bundle saved) {
        this.activity = activity;
        this.refresh = refresh;
        manager = activity.getSystemService(LocationManager.class);
        history = activity.getSharedPreferences("exact.geolocation", Context.MODE_PRIVATE);
        asking = saved != null && saved.getBoolean(ASKING) && Native.geoToken() > 0;
        status();
    }

    private boolean has(String name) {
        return activity.checkSelfPermission(name) == PERMISSION_GRANTED;
    }

    private int status() {
        boolean fine = has(ACCESS_FINE_LOCATION);
        boolean granted = fine || has(ACCESS_COARSE_LOCATION);
        // A grant can lapse or be withdrawn in Settings. Discard a permanent
        // denial whenever the observed grant changes, as the original does.
        if (granted != history.getBoolean("granted", false))
            history.edit().putBoolean("granted", granted).putBoolean("permanent", false).apply();
        int state = granted ? GRANTED : history.getBoolean("permanent", false) ? DENIED : PROMPT;
        boolean available = manager != null && manager.isLocationEnabled();
        Native.geoStatus(available ? 1 : 0, state, fine ? 1 : granted ? 2 : 0);
        return state;
    }

    void save(Bundle state) { state.putBoolean(ASKING, asking); }

    void resume() {
        resumed = true;
        // Results normally arrive before onResume. A recreated Activity may
        // miss that callback, so recheck the OS before settling the request.
        if (asking) {
            answered(new String[0], new int[0]);
            return;
        }
        if (status() != GRANTED && request != null) {
            cancel();
            deliver(active, null, REFUSED);
        } else refresh.run();
    }

    void pause() { resumed = false; }

    void destroy() {
        destroyed = true;
        cancel();
    }

    private void cancel() {
        CancellationSignal old = request;
        request = null;
        if (old != null) old.cancel();
    }

    void sync() {
        if (!resumed || destroyed || asking) return;
        int token = Native.geoToken();
        if (token == active) return;
        cancel();
        active = token;
        if (token <= 0) return;
        int state = status();
        if (state == PROMPT) {
            asking = true;
            activity.requestPermissions(PERMISSIONS.clone(), REQUEST);
        } else if (state == DENIED) deliver(token, null, REFUSED);
        else locate(token);
    }

    void answered(String[] names, int[] results) {
        if (!asking || destroyed) return;
        asking = false;
        int token = Native.geoToken();
        if (!has(ACCESS_FINE_LOCATION) && !has(ACCESS_COARSE_LOCATION)) {
            boolean fine = false, coarse = false;
            for (int i = 0; i < names.length && i < results.length; i++) {
                fine |= ACCESS_FINE_LOCATION.equals(names[i]);
                coarse |= ACCESS_COARSE_LOCATION.equals(names[i]);
            }
            if (fine && coarse && !activity.shouldShowRequestPermissionRationale(ACCESS_FINE_LOCATION)
                    && !activity.shouldShowRequestPermissionRationale(ACCESS_COARSE_LOCATION))
                history.edit().putBoolean("permanent", true).apply();
            status();
            deliver(token, null, REFUSED);
        } else {
            status();
            active = 0;
            refresh.run();
        }
    }

    private void locate(int token) {
        if (manager == null) {
            deliver(token, null, UNAVAILABLE);
            return;
        }
        try {
            String provider = Build.VERSION.SDK_INT >= 31 && manager.hasProvider(LocationManager.FUSED_PROVIDER)
                    ? LocationManager.FUSED_PROVIDER : LocationManager.GPS_PROVIDER;
            if (!manager.getAllProviders().contains(provider)) {
                deliver(token, null, UNAVAILABLE);
                return;
            }
            Location cached = manager.getLastKnownLocation(provider);
            if (cached != null && System.currentTimeMillis() - cached.getTime() <= 600000L) {
                deliver(token, cached, null);
                return;
            }
            CancellationSignal signal = new CancellationSignal();
            request = signal;
            java.util.function.Consumer<Location> receive = fix -> {
                if (signal != request || signal.isCanceled()) return;
                request = null;
                deliver(token, fix, fix == null ? UNAVAILABLE : null);
            };
            if (Build.VERSION.SDK_INT >= 31) {
                LocationRequest high = new LocationRequest.Builder(5000L)
                        .setQuality(LocationRequest.QUALITY_HIGH_ACCURACY).build();
                manager.getCurrentLocation(provider, high, signal, activity.getMainExecutor(), receive);
            } else manager.getCurrentLocation(provider, signal, activity.getMainExecutor(), receive);
        } catch (SecurityException denied) {
            cancel();
            status();
            deliver(token, null, REFUSED);
        } catch (IllegalArgumentException unavailable) {
            cancel();
            deliver(token, null, UNAVAILABLE);
        }
    }

    private void deliver(int token, Location fix, String error) {
        if (destroyed || token <= 0 || token != Native.geoToken()) return;
        double lat = fix == null ? 0 : fix.getLatitude();
        double lon = fix == null ? 0 : fix.getLongitude();
        if (Native.geoReply(token, lat, lon, error) != 0) refresh.run();
    }
}

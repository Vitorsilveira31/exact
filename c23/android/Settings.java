package dev.exact.c23;

import android.content.Context;
import android.content.SharedPreferences;
import android.util.Log;
import java.nio.charset.StandardCharsets;

// A key identifies both app and field, since the development APK can
// install a different Contract under the same Android package name.
final class Settings {
    private final SharedPreferences storage;
    private final String[] keys;
    private final String[] saved;

    Settings(Context context, int count) {
        storage = context.getSharedPreferences("contract-settings", Context.MODE_PRIVATE);
        keys = new String[count];
        saved = new String[count];
        Native.persistBegin();
        for (int i = 0; i < count; ++i) {
            keys[i] = Native.decode(Native.persistKey(i));
            try {
                String text = storage.getString(keys[i], null);
                if (text != null && (text.length() > Native.MAX_RESPONSE ||
                        !Native.persistLoad(i, text.getBytes(StandardCharsets.UTF_8))))
                    Log.w("Exact", "Stored value does not fit " + keys[i]);
            } catch (ClassCastException e) {
                Log.w("Exact", "Invalid setting for " + keys[i]);
            }
        }
        if (!Native.persistApply()) Log.w("Exact", "Stored settings refused. Keeping the current values.");
        for (int i = 0; i < count; ++i) saved[i] = Native.decode(Native.persistJson(i));
    }

    void save() {
        SharedPreferences.Editor edit = null;
        for (int i = 0; i < keys.length; ++i) {
            String value = Native.decode(Native.persistJson(i));
            if (value.equals(saved[i])) continue;
            if (value.isEmpty()) {
                Log.w("Exact", "Unable to save " + keys[i]);
                continue;
            }
            if (edit == null) edit = storage.edit();
            edit.putString(keys[i], value);
            saved[i] = value;
        }
        if (edit != null) edit.apply();
    }
}

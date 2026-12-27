package dev.exact.c23;

import android.content.Context;
import android.content.SharedPreferences;
import android.view.View;
import android.widget.TextView;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.RuntimeEnvironment;
import org.robolectric.annotation.Config;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertTrue;

// Use the native library built from tests/persist/app.contract.
@RunWith(RobolectricTestRunner.class)
@Config(manifest = Config.NONE, sdk = 35)
public final class SettingsFixture {
    @Test public void restoreThenEdit() {
        SharedPreferences settings = RuntimeEnvironment.getApplication()
                .getSharedPreferences("contract-settings", Context.MODE_PRIVATE);
        String key = "exact:persist:v1:dev.exact.persist:";
        settings.edit().putString(key + "tip", "30.25").putString(key + "units", "\"café😀\"")
                .putString(key + "active", "0").apply();
        var activity = Robolectric.buildActivity(Main.class).setup();
        try {
            View root = activity.get().findViewById(android.R.id.content);
            TextView shown = root.findViewWithTag("shown");
            assertEquals("30.25% café😀 false 1 0", shown.getText().toString());
            assertTrue(root.findViewWithTag("refuse").performClick());
            assertEquals("30.25", settings.getString(key + "tip", null));
            assertTrue(root.findViewWithTag("more").performClick());
            assertEquals("30.5% café😀 true 2 1", shown.getText().toString());
            assertEquals("30.5", settings.getString(key + "tip", null));
            assertEquals("true", settings.getString(key + "active", null));
            assertEquals("[1,30.25]", settings.getString(key + "recent", null));
            assertEquals("[\"café😀\"]", settings.getString(key + "saved", null));
        } finally {
            activity.pause().stop().destroy();
            settings.edit().clear().apply();
        }
    }
}

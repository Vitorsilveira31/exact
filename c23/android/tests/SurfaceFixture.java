package dev.exact.c23;

import android.app.Application;
import android.content.Context;
import android.view.View;
import android.view.ViewGroup;
import android.widget.EditText;
import java.util.LinkedHashMap;
import java.util.List;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.annotation.Config;
import org.robolectric.shadows.ShadowLooper;

import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

// Exercise the application's public opt-in API with the unmodified corpus.
@RunWith(RobolectricTestRunner.class)
@Config(manifest = Config.NONE, sdk = 35, application = SurfaceFixture.App.class)
public final class SurfaceFixture {
    public static final class App extends Application implements ContractSurface.Provider {
        final LinkedHashMap<String, Binding> opened = new LinkedHashMap<>();
        boolean enabled = true;

        @Override public ContractSurface open(Context context, String name, ContractSurface.Channel channel) {
            if (!enabled) return null;
            Binding surface = new Binding(context, channel);
            assertNull(name, opened.put(name, surface));
            return surface;
        }

        Binding binding(String name, int size) {
            Binding surface = opened.get(name);
            assertNotNull(name, surface);
            assertNotNull(name, surface.inputs);
            assertEquals(name, size, surface.inputs.size());
            assertEquals(name, 1, surface.updates);
            return surface;
        }
    }

    private static final class Binding implements ContractSurface {
        final Channel channel;
        final View drawing;
        List<Input> inputs;
        int updates, closes;

        Binding(Context context, Channel channel) {
            this.channel = channel;
            drawing = new View(context);
            drawing.setBackgroundColor(0xff2685b0);
        }

        @Override public View view() { return drawing; }

        @Override public void update(List<Input> next) {
            inputs = next;
            updates++;
        }

        @Override public void close() { closes++; }

        void input(int index, String name, String type, String json) {
            Input input = inputs.get(index);
            assertEquals(name, input.name);
            assertEquals(type, input.type);
            assertEquals(json, input.json);
        }
    }

    private static void hud(App app, View root) {
        Binding world = app.binding("world", 0);
        Binding status = app.binding("status", 0);
        assertEquals("Beacons 0 / 3", label(root, "hud"));
        status.channel.publish("{\"ready\":true}");
        ShadowLooper.idleMainLooper();
        assertEquals("Beacons 0 / 3", label(root, "hud"));
        world.channel.publish("{\"beacons\":2,\"ready\":true}");
        ShadowLooper.idleMainLooper();
        assertEquals("Beacons 2 / 3", label(root, "hud"));
        // Both shapes observing world must accept the same snapshot.
        world.channel.publish("{\"beacons\":3}");
        ShadowLooper.idleMainLooper();
        assertEquals("Beacons 2 / 3", label(root, "hud"));
        world.channel.publish(null);
        ShadowLooper.idleMainLooper();
        assertEquals("Beacons 0 / 3", label(root, "hud"));
        assertEquals(1, world.updates);
    }

    private static void canvas(App app, View root) {
        Binding map = app.binding("map", 2);
        Binding sky = app.binding("aurora", 1);
        assertEquals(2, app.opened.size());
        assertNotNull(root.findViewWithTag("bare"));
        map.input(0, "", "number", "1");
        map.input(1, "", "string", "\"caltrain\"");
        sky.input(0, "", "string", "\"1\"");
        ViewGroup view = root.findViewWithTag("map");
        assertNotNull(view.findViewWithTag("map-children"));
        assertEquals(dp(root, 240), view.getHeight());
        assertEquals(view.getWidth(), map.drawing.getWidth());
        assertEquals(view.getHeight(), map.drawing.getHeight());
        assertEquals(0xff2685b0, render(view).getPixel(view.getWidth() - 1, view.getHeight() - 1));
        tap(root, "zoom");
        assertEquals("Zoom 2", label(view, "zoom-label"));
        map.input(0, "", "number", "2");
        sky.input(0, "", "string", "\"2\"");
        tap(root, "sky-zoom");
        assertEquals("Zoom 3", label(view, "zoom-label"));
        map.input(0, "", "number", "3");
        sky.input(0, "", "string", "\"3\"");
        map.channel.message("São Paulo 🗺");
        ShadowLooper.idleMainLooper();
        EditText label = root.findViewWithTag("sky-label");
        assertEquals("São Paulo 🗺", label.getText().toString());
        sky.channel.message("unbound");
        map.channel.message("truncated\0message");
        ShadowLooper.idleMainLooper();
        assertEquals("São Paulo 🗺", label.getText().toString());
        assertEquals(3, map.updates);
        assertEquals(3, sky.updates);
    }

    @Test public void surfaceLifecycle() {
        String contract = System.getProperty("contract");
        var activity = Robolectric.buildActivity(Main.class).setup();
        App app = (App)activity.get().getApplication();
        try {
            View root = activity.get().findViewById(android.R.id.content);
            resize(root, 360, 800);
            assertNull(activity.get().gallery);
            switch (contract) {
                case "surface-empty":
                    app.binding("world", 0);
                    break;
                case "surface-short":
                    app.binding("world", 1).input(0, "", "number", "7");
                    break;
                case "surface-named":
                    Binding world = app.binding("world", 2);
                    world.input(0, "seed", "number", "7");
                    world.input(1, "paused", "boolean", "false");
                    break;
                case "surface":
                    hud(app, root);
                    break;
                case "canvas":
                    canvas(app, root);
                    break;
                default:
                    fail(contract);
            }
        } finally {
            activity.pause().stop().destroy();
        }
        for (Binding surface : app.opened.values()) assertEquals(1, surface.closes);
        if (!"canvas".equals(contract)) return;

        // An unavailable renderer leaves the authored children intact.
        // A channel from the first activity cannot target the next one.
        app.enabled = false;
        var next = Robolectric.buildActivity(Main.class).setup();
        try {
            View root = next.get().findViewById(android.R.id.content);
            app.opened.get("map").channel.message("stale");
            ShadowLooper.idleMainLooper();
            assertEquals("São Paulo 🗺", label(root, "sky-label"));
            tap(root, "sky-zoom");
            assertEquals("Zoom 4", label(root, "zoom-label"));
        } finally {
            next.pause().stop().destroy();
        }
    }
}

package dev.exact.c23;

import android.app.Activity;
import android.os.Handler;
import android.os.Looper;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.Objects;

import static android.view.ViewGroup.LayoutParams.MATCH_PARENT;
import static dev.exact.c23.Native.decode;

/** A Contract canvas keeps its child controls even when the app supplies no renderer. */
final class SurfaceCanvas extends FrameLayout {
    final LinearLayout content;
    private final ContractSurface.Provider provider;
    private final String name;
    private final int node;
    private final Runnable refresh;
    private boolean opened;
    private Link link;
    private ContractSurface surface;
    private View drawing;
    private List<ContractSurface.Input> inputs;

    SurfaceCanvas(Activity activity, int node, String name, Runnable refresh) {
        super(activity);
        this.node = node;
        this.name = name;
        this.refresh = refresh;
        provider = activity.getApplication() instanceof ContractSurface.Provider
                ? (ContractSurface.Provider)activity.getApplication() : null;
        content = new LinearLayout(activity);
        content.setOrientation(LinearLayout.VERTICAL);
        addView(content, MATCH_PARENT, MATCH_PARENT);
    }

    void sync(boolean shown) {
        if (!shown) {
            close();
            return;
        }
        if (provider == null) return;
        if (!opened) {
            opened = true;
            link = new Link(this);
            surface = provider.open(getContext(), name, link);
            if (surface == null) {
                link.close();
                link = null;
                return;
            }
            drawing = surface.view();
            addView(drawing, 0, new LayoutParams(MATCH_PARENT, MATCH_PARENT));
        }
        if (surface == null) return;
        int count = Native.surfaceCount(node);
        List<ContractSurface.Input> next = new ArrayList<>(count);
        for (int i = 0; i < count; i++) {
            next.add(new ContractSurface.Input(decode(Native.surfaceArgName(node, i)),
                    decode(Native.surfaceArgType(node, i)), decode(Native.surfaceArgJson(node, i))));
        }
        if (next.equals(inputs)) return;
        inputs = Collections.unmodifiableList(next);
        surface.update(inputs);
    }

    void close() {
        opened = false;
        if (link != null) link.close();
        link = null;
        if (surface != null) {
            removeView(drawing);
            surface.close();
            surface = null;
            drawing = null;
            inputs = null;
        }
    }

    // A renderer may publish its first snapshot from open() or update().
    // Queue delivery so the current Contract refresh completes before reentry.
    private static final class Link implements ContractSurface.Channel {
        private final Handler ui = new Handler(Looper.getMainLooper());
        private volatile SurfaceCanvas owner;

        Link(SurfaceCanvas owner) { this.owner = owner; }

        @Override public void message(String text) { send(false, Objects.requireNonNull(text)); }
        @Override public void publish(String json) { send(true, json); }

        private void send(boolean publish, String value) {
            if (owner == null || value != null && value.length() > Native.MAX_RESPONSE) return;
            ui.post(() -> {
                SurfaceCanvas canvas = owner;
                if (canvas == null) return;
                byte[] bytes = value == null ? null : value.getBytes(StandardCharsets.UTF_8);
                Native.clock();
                if (Native.surfacePost(canvas.node, publish, bytes)) canvas.refresh.run();
            });
        }

        void close() {
            owner = null;
            ui.removeCallbacksAndMessages(null);
        }
    }
}

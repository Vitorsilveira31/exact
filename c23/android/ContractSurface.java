package dev.exact.c23;

import android.content.Context;
import android.view.View;
import java.util.List;
import java.util.Objects;

/** An app-owned Android view underneath a canvas's Contract children. */
public interface ContractSurface {
    /** Implement on the app's Application. Return null for a surface the app does not provide. */
    interface Provider {
        ContractSurface open(Context context, String name, Channel channel);
    }

    /** Calls from any thread are delivered in order until the canvas closes. */
    interface Channel {
        /** Dispatch to this canvas's message action. */
        void message(String text);
        /** Publish an object to exactSurface readers of this name. Null restores the typed defaults. */
        void publish(String json);
    }

    /** A positional input has an empty name. Strings in json include their quotes. */
    final class Input {
        public final String name, type, json;

        Input(String name, String type, String json) {
            this.name = name;
            this.type = type;
            this.json = json;
        }

        @Override public boolean equals(Object other) {
            if (!(other instanceof Input)) return false;
            Input input = (Input)other;
            return name.equals(input.name) && type.equals(input.type) && json.equals(input.json);
        }

        @Override public int hashCode() {
            return Objects.hash(name, type, json);
        }
    }

    /** Called once on the main thread. Supply an unattached view for this instance. */
    View view();

    /** Receives an immutable snapshot on opening and whenever an input changes. */
    void update(List<Input> inputs);

    /** Release any app resources when the canvas disappears or the activity is destroyed. */
    default void close() {}
}

package android.provider;

import android.content.ContentResolver;

public final class Settings {
    public static final class System {
        public static final String TIME_12_24 = "time_12_24";
        /** The hours that the person chose. */
        public static String chosen;

        public static String getString(ContentResolver resolver, String name) {
            return TIME_12_24.equals(name) ? chosen : null;
        }
    }
}

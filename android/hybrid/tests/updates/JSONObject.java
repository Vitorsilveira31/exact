package org.json;

/** Replaces the class of android.jar, whose constructor only throws. Every key holds {@link #value}. */
public final class JSONObject {
    public static String value;

    public JSONObject(String text) {}

    public String getString(String key) {
        return value;
    }
}

package org.json;

import java.util.ArrayList;
import java.util.List;

/** Arrays of numbers, strings, nulls and arrays, written without spaces. */
public class JSONArray {
    private final List<Object> items = new ArrayList<>();
    private int at;

    public JSONArray(String text) {
        this(text, 0);
        if (at != text.length()) throw new IllegalArgumentException(text);
    }

    private JSONArray(String text, int start) {
        at = start + 1;
        while (text.charAt(at) != ']') {
            if (text.charAt(at) == ',') at++;
            items.add(item(text));
        }
        at++;
    }

    private Object item(String text) {
        if (text.charAt(at) == '[') {
            JSONArray inner = new JSONArray(text, at);
            at = inner.at;
            return inner;
        }
        if (text.charAt(at) == '"') {
            StringBuilder out = new StringBuilder();
            while (text.charAt(++at) != '"') {
                if (text.charAt(at) == '\\') at++;
                out.append(text.charAt(at));
            }
            at++;
            return out.toString();
        }
        int start = at;
        while (",]".indexOf(text.charAt(at)) < 0) at++;
        String word = text.substring(start, at);
        return word.equals("null") ? null : (Object) Double.valueOf(word);
    }

    public int length() { return items.size(); }
    public int getInt(int index) { return (int) getDouble(index); }
    public long getLong(int index) { return (long) getDouble(index); }
    public double getDouble(int index) { return (Double) items.get(index); }
    public String getString(int index) { return (String) items.get(index); }
    public JSONArray getJSONArray(int index) { return (JSONArray) items.get(index); }

    public JSONArray optJSONArray(int index) {
        return index < items.size() && items.get(index) instanceof JSONArray inner ? inner : null;
    }
}

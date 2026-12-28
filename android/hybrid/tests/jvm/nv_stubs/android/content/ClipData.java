package android.content;

public class ClipData {
    public record Item(android.net.Uri uri) {}
    public final java.util.List<Item> items = new java.util.ArrayList<>();
    public ClipData(CharSequence label, String[] types, Item first) { this(label.toString()); addItem(first); }
    public void addItem(Item item) { items.add(item); }
    final String text;
    private ClipData(String text) { this.text = text; }
    public static ClipData newPlainText(CharSequence label, CharSequence text) { return new ClipData(text.toString()); }
}

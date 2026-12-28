package androidx.webkit;

public class WebMessageCompat {
    public static final int TYPE_STRING = 0;
    public static final int TYPE_ARRAY_BUFFER = 1;
    private final String data;
    public WebMessageCompat(String data) { this.data = data; }
    public int getType() { return data == null ? TYPE_ARRAY_BUFFER : TYPE_STRING; }
    public String getData() {
        if (data == null) throw new IllegalStateException();
        return data;
    }
}

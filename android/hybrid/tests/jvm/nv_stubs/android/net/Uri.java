package android.net;

public class Uri implements android.os.Parcelable {
    public int describeContents() { return 0; }
    public void writeToParcel(android.os.Parcel out, int flags) { throw new UnsupportedOperationException(); }
    public String getAuthority() { return uri.getAuthority(); }
    public java.util.List<String> getPathSegments() { return java.util.List.of(uri.getPath().substring(1).split("/")); }
    public Uri normalizeScheme() { return this; }

    private final java.net.URI uri;

    private final String text;

    // java.net.URI refuses an address that ends before its host.
    private Uri(String value) {
        text = value;
        uri = java.net.URI.create(value.matches("https?:/{0,2}") ? "http:///" : value);
    }
    public static Uri parse(String value) { return new Uri(value); }
    public String getScheme() { return uri.getScheme(); }
    public String getHost() { return uri.getHost() == null && text.contains("://") ? "" : uri.getHost(); }
    @Override public String toString() { return text; }
}

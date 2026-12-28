package android.webkit;

public class WebStorage {
    private static final WebStorage only = new WebStorage();
    public int deletedForTest;
    public static WebStorage getInstance() { return only; }
    public void deleteAllData() { deletedForTest++; }
}

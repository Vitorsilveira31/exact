package android.webkit;

public class WebSettings {
    private boolean scripts = true;
    public void setJavaScriptEnabled(boolean value) { scripts = value; }
    public boolean getJavaScriptEnabled() { return scripts; }
    public void setAllowFileAccess(boolean value) { if (value) throw new AssertionError(); }
    public void setAllowContentAccess(boolean value) { if (value) throw new AssertionError(); }
    public void setGeolocationEnabled(boolean value) { if (value) throw new AssertionError(); }
    private boolean blocked;
    public void setBlockNetworkLoads(boolean value) { blocked = value; }
    public boolean getBlockNetworkLoads() { return blocked; }
    private boolean windows;
    public void setSupportMultipleWindows(boolean value) { windows = value; }
    public boolean supportMultipleWindows() { return windows; }
    private boolean storage;
    public void setDomStorageEnabled(boolean value) { storage = value; }
    public boolean getDomStorageEnabled() { return storage; }
}

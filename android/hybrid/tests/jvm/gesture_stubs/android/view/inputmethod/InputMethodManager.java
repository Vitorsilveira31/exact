package android.view.inputmethod;

public final class InputMethodManager {
    public int hides;
    public boolean openForTest;

    public boolean hideSoftInputFromWindow(android.os.IBinder window, int flags) {
        hides++;
        openForTest = false;
        return true;
    }
    public boolean showSoftInput(android.view.View view, int flags) {
        openForTest = true;
        return true;
    }
    public void restartInput(android.view.View view) {}
    public void updateSelection(android.view.View view, int start, int end, int from, int to) {}
}

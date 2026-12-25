package android.view.inputmethod;

public final class InputMethodManager {
    public int hides;

    public boolean hideSoftInputFromWindow(android.os.IBinder window, int flags) {
        hides++;
        return true;
    }
}

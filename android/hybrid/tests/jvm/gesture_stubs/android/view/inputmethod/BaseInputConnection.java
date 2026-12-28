package android.view.inputmethod;

import android.view.KeyEvent;
import android.view.View;

public abstract class BaseInputConnection implements InputConnection {
    public BaseInputConnection(View view, boolean editor) {}
    public boolean sendKeyEvent(KeyEvent event) { return false; }
}

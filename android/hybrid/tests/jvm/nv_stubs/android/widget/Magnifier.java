package android.widget;

import android.view.View;

public class Magnifier {
    public void show(float x, float y) {}
    public void dismiss() {}
    public static class Builder {
        public Builder(View view) {}
        public Magnifier build() { return new Magnifier(); }
    }
}

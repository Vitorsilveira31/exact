package android.widget;

import android.content.Context;
import android.content.res.ColorStateList;
import android.view.View;

public class SeekBar extends View {
    public interface OnSeekBarChangeListener {
        void onProgressChanged(SeekBar bar, int progress, boolean fromUser);
        void onStartTrackingTouch(SeekBar bar);
        void onStopTrackingTouch(SeekBar bar);
    }

    public SeekBar(Context context) { super(context); }
    public void setMax(int max) {}
    public void setProgressTintList(ColorStateList tint) {}
    public void setThumbTintList(ColorStateList tint) {}
    public void setProgressBackgroundTintList(ColorStateList tint) {}
    public void setSplitTrack(boolean split) {}
    public void setOnSeekBarChangeListener(OnSeekBarChangeListener listener) {}
    public int getProgress() { return 0; }
    public void setProgress(int progress) {}
}

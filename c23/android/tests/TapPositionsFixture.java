package dev.exact.c23;

import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.TextView;

import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.annotation.Config;

import static org.junit.Assert.*;

@RunWith(RobolectricTestRunner.class)
@Config(manifest = Config.NONE, sdk = 35)
public final class TapPositionsFixture {
    private static void tap(View photo, long time, float x) {
        float dp = photo.getResources().getDisplayMetrics().density;
        for (int action : new int[]{MotionEvent.ACTION_DOWN, MotionEvent.ACTION_UP}) {
            boolean up = action == MotionEvent.ACTION_UP;
            MotionEvent event = MotionEvent.obtain(time, time + (up ? 25 : 0), action,
                    (up ? x : x - 1) * dp, 28 * dp, 0);
            try {
                assertTrue(photo.dispatchTouchEvent(event));
            } finally {
                event.recycle();
            }
        }
    }

    @Test public void lastLiftRelativeToHandlingView() {
        var activity = Robolectric.buildActivity(Main.class).setup();
        try {
            ViewGroup content = activity.get().findViewById(android.R.id.content);
            ViewGroup page = (ViewGroup)content.getChildAt(0);
            ViewGroup root = (ViewGroup)page.getChildAt(0);
            TextView result = root.findViewWithTag("result");
            View first = root.getChildAt(0), second = root.getChildAt(1);
            tap(first, 1000, 11);
            assertEquals("0", result.getText().toString());
            tap(first, 1120, 13);
            assertEquals("13", result.getText().toString());
            tap(second, 1250, 22);
            assertEquals("13", result.getText().toString());
            tap(second, 1370, 25);
            assertEquals("32", result.getText().toString());
        } finally {
            activity.pause().stop().destroy();
        }
    }
}

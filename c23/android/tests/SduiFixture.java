package dev.exact.c23;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.view.MotionEvent;
import android.view.View;
import android.widget.EditText;
import android.widget.SeekBar;
import java.nio.charset.StandardCharsets;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

final class SduiFixture {
    private static Bitmap draw(View v) {
        Bitmap bitmap=Bitmap.createBitmap(v.getWidth(),v.getHeight(),Bitmap.Config.ARGB_8888);
        v.draw(new Canvas(bitmap));
        return bitmap;
    }

    static void exercise(View root) {
        resize(root,420,850);
        assertTrue(Native.sdui());
        assertEquals(0,Native.requestCount());
        assertEquals("X3RS",new String(Native.demoData(0),0,4,StandardCharsets.US_ASCII));
        assertNotNull(root.findViewWithTag("demo-remote-feed"));
        assertTrue(label(root,"headline").startsWith("Overview Feed"));
        EditText note=root.findViewWithTag("scratch");
        note.setText("A local note");
        tap(root,"local-clicks");
        tap(root,"bump_counter");
        assertTrue(label(root,"summary").contains("Server action clicks: 1"));
        tap(root,"refresh_feed");
        assertTrue(label(root,"island_status").contains("rev v3"));
        tap(root,"toggle_unknown");
        View fallback=root.findViewWithTag("fallback");
        assertTrue(label(root,"fallback").contains("FutureChartV9"));
        assertEquals(View.VISIBLE,fallback.getVisibility());
        tap(root,"toggle_unknown");
        assertEquals(View.GONE,fallback.getVisibility());
        tap(root,"section-finance");
        assertTrue(label(root,"headline").startsWith("Finance Feed"));
        tap(root,"section-study");
        assertTrue(label(root,"headline").startsWith("Study Feed"));
        assertEquals("A local note",note.getText().toString());
        assertEquals("Local Island Clicks: 1",label(root,"local-clicks"));

        tap(root,"nav-widgets");
        resize(root,420,850);
        assertNull(root.findViewWithTag("demo-remote-feed"));
        assertNotNull(root.findViewWithTag("demo-widget-mortgage"));
        assertEquals("$2,528.27",label(root,"k_pmt"));
        for (String tag:new String[]{"s_loan","s_apr","s_years"}) {
            SeekBar slider=root.findViewWithTag(tag);
            String previous=label(root,"k_pmt");
            touch(slider,MotionEvent.ACTION_DOWN,96,19);
            touch(slider,MotionEvent.ACTION_MOVE,60,19);
            touch(slider,MotionEvent.ACTION_UP,60,19);
            assertNotEquals(tag,previous,label(root,"k_pmt"));
        }
        View chart=root.findViewWithTag("c_amort");
        Bitmap b=draw(chart);
        assertEquals(0xffbfdbfe,b.getPixel(b.getWidth()/4,b.getHeight()*3/4));
        assertEquals(0xfff1f5f9,b.getPixel(b.getWidth()*3/4,b.getHeight()/4));
        b.recycle();
        touch(chart,MotionEvent.ACTION_DOWN,33,10);
        touch(chart,MotionEvent.ACTION_MOVE,249,10);
        assertTrue(label(root,"scrub").startsWith("Scrubbing point"));
        touch(chart,MotionEvent.ACTION_UP,249,10);

        for (String choice:new String[]{"btn_a","btn_b","btn_a"}) tap(root,choice);
        assertEquals("Quiz complete! Final score: 3/3",label(root,"status"));
        tap(root,"btn_emit");
        assertTrue(label(root,"quiz-event").contains("\"score\":3"));
        tap(root,"btn_reset");
        assertTrue(label(root,"status").startsWith("Question 1 of 3"));
        View formula=root.findViewWithTag("formula");
        assertTrue(formula.getContentDescription().toString().contains("\\frac"));
        View diagram=root.findViewWithTag("pipeline");
        assertTrue(diagram.getContentDescription().toString().contains("X3RS / X3WD Wire"));
        b=draw(diagram);
        assertEquals(0xffdbeafe,b.getPixel(b.getWidth()/18,b.getHeight()/7));
        b.recycle();

        tap(root,"nav-artifacts");
        resize(root,420,850);
        assertNotNull(root.findViewWithTag("demo-artifact-preview"));
        assertNotNull(root.findViewWithTag("demo-artifact-host"));
        assertNull(root.findViewWithTag("demo-widget-quiz"));
        tap(root,"nav-home");
        assertTrue(label(root,"headline").startsWith("Overview Feed"));
        assertEquals("A local note",note.getText().toString());
    }
}

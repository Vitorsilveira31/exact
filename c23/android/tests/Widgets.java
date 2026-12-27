package dev.exact.c23;

import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.ScrollView;
import android.widget.TextView;

import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.annotation.Config;

import static org.junit.Assert.*;

@RunWith(RobolectricTestRunner.class)
@Config(manifest = Config.NONE, sdk = 35)
public final class Widgets {
    @Test public void originalContract() {
        var activity = Robolectric.buildActivity(Main.class).setup();
        try {
            ViewGroup content = activity.get().findViewById(android.R.id.content);
            ScrollView scroll = (ScrollView) content.getChildAt(0);
            View root = scroll.getChildAt(0);
            switch (System.getProperty("contract")) {
                case "hello":
                    assertEquals("Hello world", ((TextView) root).getText().toString());
                    break;
                case "counter":
                    counter(root);
                    break;
                case "input-change":
                    input(root);
                    break;
                case "testid-dynamic":
                    dynamicIds(root);
                    break;
                case "material-specimens":
                    TextView intro = (TextView) ((ViewGroup) root).getChildAt(0);
                    assertEquals("Launch with x_plan naming a specimen's plan.", intro.getText());
                    break;
                case "checkbox-checked":
                    CheckBox mark = root.findViewWithTag("specimen");
                    assertTrue(mark.isChecked());
                    assertEquals("Done", mark.getContentDescription());
                    assertEquals(ViewGroup.LayoutParams.WRAP_CONTENT, mark.getLayoutParams().width);
                    break;
                case "text-field-disabled":
                    EditText field = root.findViewWithTag("specimen");
                    assertFalse(field.isEnabled());
                    assertEquals("Moby-Dick", field.getText().toString());
                    assertEquals(Math.round(280 * field.getResources().getDisplayMetrics().density),
                            field.getLayoutParams().width);
                    break;
                case "filled-button":
                    Button save = root.findViewWithTag("specimen");
                    assertTrue(save.isEnabled());
                    assertEquals("Save", save.getText());
                    assertEquals(Math.round(40 * save.getResources().getDisplayMetrics().density), save.getMinHeight());
                    break;
                default:
                    fail("Unknown Contract");
            }
        } finally {
            activity.pause().stop().destroy();
        }
    }

    private static void counter(View root) {
        TextView message = root.findViewWithTag("msg");
        Button inc = root.findViewWithTag("inc");
        Button add = root.findViewWithTag("add");
        assertEquals("hi: 0 (0)", message.getText());
        assertEquals("Inc", inc.getText());
        assertEquals("Add", add.getText());
        inc.performClick();
        assertEquals("hi: 1 (2)", message.getText());
        add.performClick();
        assertEquals("hi!: 7 (14)", message.getText());
    }

    private static void input(View root) {
        EditText first = root.findViewWithTag("first");
        EditText last = root.findViewWithTag("last");
        TextView full = root.findViewWithTag("full");
        TextView meta = root.findViewWithTag("meta");
        first.setText("Ada");
        last.setText("Lovelace");
        assertEquals("Ada Lovelace", full.getText());
        assertEquals("last 2", meta.getText());

        first.setText("Vitória 🚂");
        assertEquals("Vitória 🚂 Lovelace", full.getText());
        // Rejected edits must also restore the field the user sees.
        first.setText("🚂".repeat(256));
        assertEquals("Vitória 🚂", first.getText().toString());
        assertEquals("last 3", meta.getText());
        last.setText("");
        first.setText("");
        assertEquals("", full.getText());
        assertEquals("last 5", meta.getText());
    }

    private static void dynamicIds(View root) {
        TextView hits = root.findViewWithTag("hits");
        View first = root.findViewWithTag("btn-a");
        first.performClick();
        assertEquals("1", hits.getText());
        root.findViewWithTag("flip").performClick();
        assertSame(first, root.findViewWithTag("btn-b"));
        root.findViewWithTag("btn-a").performClick();
        first.performClick();
        assertEquals("121", hits.getText());
    }
}

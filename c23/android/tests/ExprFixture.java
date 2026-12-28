package dev.exact.c23;

import android.util.JsonReader;
import android.view.View;
import android.view.ViewGroup;
import android.widget.TextView;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.concurrent.LinkedBlockingQueue;
import java.util.concurrent.TimeUnit;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.annotation.Config;

import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

@RunWith(RobolectricTestRunner.class)
@Config(manifest = Config.NONE, sdk = 35, qualifiers = "mdpi")
public final class ExprFixture {
    // The original Chromium record preserves document order, including
    // hidden branches that omit a label and nested loops of different lengths.
    private static void checkLabels(ViewGroup column) throws Exception {
        try (JsonReader input = new JsonReader(Files.newBufferedReader(Path.of("../web/tests/expr-chrome.json")))) {
            input.beginObject();
            int labels = 0;
            while (input.hasNext()) {
                if (!input.nextName().equals("texts")) {
                    input.skipValue();
                    continue;
                }
                input.beginObject();
                while (input.hasNext()) {
                    String id = input.nextName();
                    TextView text = (TextView) column.getChildAt(labels++);
                    assertNotNull(id, text);
                    assertEquals(id, text.getTag());
                    assertEquals(id, input.nextString(), text.getText().toString());
                    assertEquals(id, ViewGroup.LayoutParams.WRAP_CONTENT, text.getLayoutParams().height);
                }
                input.endObject();
            }
            input.endObject();
            assertEquals(636, labels);
            assertEquals(labels, column.getChildCount());
        }
    }

    @Test public void allExpressions() throws Exception {
        var activity = Robolectric.buildActivity(Main.class);
        var requests = new LinkedBlockingQueue<Reply>();
        activity.get().connections = url -> new Reply(url, requests);
        activity.setup();
        try {
            View root = activity.get().findViewById(android.R.id.content);
            Reply rows = requests.poll(5, TimeUnit.SECONDS);
            assertNotNull(rows);
            assertEquals("https://expr.example/rows", rows.getURL().toString());
            assertNull(root.findViewWithTag("c0-a"));
            rows.reply(200, Files.readString(Path.of("../apps/web-fixture/expr/rows.json")));
            for (int i = 0; i < 100 && root.findViewWithTag("c0-a") == null; ++i) {
                Thread.sleep(10);
                frames(1);
            }
            View first = root.findViewWithTag("c0-a");
            assertNotNull(first);
            ViewGroup column = (ViewGroup) first.getParent();
            checkLabels(column);
            activity.get().refreshRows();
            checkLabels(column);
            root.measure(View.MeasureSpec.makeMeasureSpec(390, View.MeasureSpec.EXACTLY),
                    View.MeasureSpec.makeMeasureSpec(844, View.MeasureSpec.EXACTLY));
            root.layout(0, 0, 390, 844);
            View last = column.getChildAt(column.getChildCount() - 1);
            assertTrue(last.getTop() > 6 * dp(root, 96));
            assertTrue(last.getBottom() <= column.getHeight());
            assertTrue(requests.isEmpty());
        } finally {
            activity.pause().stop().destroy();
        }
    }
}

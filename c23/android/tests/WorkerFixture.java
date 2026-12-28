package dev.exact.c23;

import android.app.Application;
import android.view.View;
import android.view.ViewGroup;
import android.widget.EditText;
import java.util.ArrayList;
import java.util.List;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.annotation.Config;

import static dev.exact.c23.ModernFixture.displayed;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

@RunWith(RobolectricTestRunner.class)
@Config(manifest = Config.NONE, sdk = 35, application = WorkerFixture.App.class)
public final class WorkerFixture {
    public static final class App extends Application implements ContractWorker {
        final List<String> reads = new ArrayList<>(), writes = new ArrayList<>();
        @Override public String invoke(String name, String args, boolean mutation) {
            (mutation ? writes : reads).add(name + args);
            switch (name) {
                case "stations":
                    String a = "{\"id\":\"a\",\"name\":\"Estação 🚉\"}";
                    String b = "{\"id\":\"b\",\"name\":\"Sul\"}";
                    return "[\"desc\"]".equals(args) ? "[" + b + "," + a + "]" : "[" + a + "," + b + "]";
                case "app": return "{\"ios\":false,\"viewer\":{\"id\":\"u\",\"name\":\"Lúcia\"}}";
                case "command": return "{\"ok\":true}";
                case "departures": return "[{\"id\":\"b\",\"train\":42,\"at\":60000}]";
                case "echo": return args.substring(1, args.length() - 1);
                case "tick": return "[{\"id\":\"b\",\"tags\":[]}]";
                case "rows": return "[{\"id\":\"r\",\"title\":\"Pick\"}]";
                case "coins":
                    return "[{\"id\":\"coin\",\"series\":[0,10],\"lo\":0,\"hi\":10,\"flash\":true,\"tags\":[\"x\",\"y\"]}]";
                case "sessions": return "[{\"code\":\"12\",\"name\":\"Talk\",\"file\":\"a.md\"}]";
                case "loadQuestions": case "loadPeople": return "[]";
                case "loadPosts": return "[{\"id\":\"42\",\"title\":\"News\",\"person\":\"7\"}]";
                default: throw new AssertionError(name);
            }
        }
    }

    @Test public void applicationOperations() {
        var activity = Robolectric.buildActivity(Main.class).setup();
        try {
            App app = (App)activity.get().getApplication();
            ViewGroup content = activity.get().findViewById(android.R.id.content);
            View root = content.getChildAt(0);
            resize(root, 390, 844);
            switch (System.getProperty("contract")) {
                case "worker-use":
                    displayed(root, "Estação 🚉");
                    tap(root, "station-a");
                    displayed(root, "a");
                    assertEquals(List.of("stations[]"), app.reads);
                    break;
                case "worker-instance":
                    tap(root, "count-a");
                    tap(root, "flip");
                    displayed(root, "a 1 2");
                    displayed(root, "b 0 0");
                    assertEquals(List.of("stations[\"asc\"]", "stations[\"desc\"]"), app.reads);
                    break;
                case "worker-instance-args":
                    EditText field = root.findViewWithTag("profile-name");
                    assertEquals("Lúcia", field.getText().toString());
                    field.setText("João \"🚉\"");
                    tap(root, "save-profile");
                    assertEquals(List.of("app[true]"), app.reads);
                    assertEquals(List.of("command[\"profile\",\"João \\\"🚉\\\"\"]"), app.writes);
                    break;
                case "worker-records":
                    displayed(root, "Groceries pinned");
                    tap(root, "retitle");
                    tap(root, "save");
                    displayed(root, "Errands pinned");
                    assertEquals(2, app.reads.size());
                    break;
                case "worker-empty-list":
                    displayed(root, "0 coins");
                    tap(root, "tick");
                    displayed(root, "1 coins");
                    assertEquals(List.of("tick[]"), app.writes);
                    break;
                case "worker-now-screen":
                    tap(root, "dep-b");
                    displayed(root, "at b");
                    assertTrue(app.reads.contains("departures[\"b\"]"));
                    break;
                case "worker-search":
                    displayed(root, "markdown");
                    displayed(root, "1 named");
                    break;
                case "worker-lists":
                    displayed(root, "1 tagged");
                    displayed(root, "x·y");
                    break;
                case "worker-list-construction":
                    tap(root, "r");
                    displayed(root, "2,1,1");
                    break;
                case "worker-routes":
                    assertTrue(displayed(root, "Push post").performClick());
                    displayed(root, "News");
                    assertTrue(app.reads.contains("loadPosts[[\"42\"]]"));
                    break;
                default: fail(System.getProperty("contract"));
            }
        } finally {
            activity.pause().stop().destroy();
        }
    }
}

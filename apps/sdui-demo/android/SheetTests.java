package dev.exact.sdui;

import android.app.Activity;
import android.os.Bundle;
import android.util.Log;
import android.view.View;
import android.view.ViewGroup;
import android.view.inspector.WindowInspector;
import android.webkit.WebView;
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.Callable;
import java.util.concurrent.FutureTask;

/** Opens sheets through the demo's Java bridge and closes the one on top. */
public final class SheetTests extends Activity {
    /** How often the bridge told the host library that a sheet closed. */
    private static native long dismissals();

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        ExactSduiBridge.loadLibrary("sdui_android");
        new Thread(() -> {
            String failure;
            try {
                failure = failure();
            } catch (Exception error) {
                failure = error.toString();
            }
            Log.i("ExactArtifactSheet", failure == null
                ? "ARTIFACT_SHEET_PASSED" : "ARTIFACT_SHEET_FAILED " + failure);
        }).start();
    }

    private String failure() throws Exception {
        ExactSduiBridge lower = new ExactSduiBridge(1, 1, 800f);
        ExactSduiBridge upper = new ExactSduiBridge(2, 1, 800f);
        onUi(() -> {
            open(lower, "lower");
            // Android reports that this sheet closed only after the next one is open.
            open(upper, "replaced");
            open(upper, "top");
            return null;
        });
        String failure = expect("opened", 1, "lower", "top");
        if (failure != null) return failure;
        onUi(() -> { upper.dismissArtifactSheet(); return null; });
        failure = expect("closed the top", 2, "lower");
        if (failure != null) return failure;
        onUi(() -> { lower.dismissArtifactSheet(); return null; });
        return expect("closed both", 3);
    }

    private void open(ExactSduiBridge bridge, String title) {
        bridge.openArtifactSheet(this, title, "<title>" + title + "</title>");
    }

    private String expect(String step, long closed, String... titles) throws Exception {
        String wanted = List.of(titles) + ", dismissals: " + closed;
        String seen = "";
        for (int i = 0; i < 300; i += 1) {
            seen = onUi(() -> sheets() + ", dismissals: " + dismissals());
            if (seen.equals(wanted)) return null;
            Thread.sleep(50);
        }
        return step + ": " + seen;
    }

    /** The titles of the documents in this app's windows, from the oldest window to the newest. */
    private static List<String> sheets() {
        List<String> titles = new ArrayList<>();
        for (View window : WindowInspector.getGlobalWindowViews()) addTitles(window, titles);
        return titles;
    }

    private static void addTitles(View view, List<String> titles) {
        if (view instanceof WebView) {
            titles.add(((WebView) view).getTitle());
        } else if (view instanceof ViewGroup) {
            ViewGroup group = (ViewGroup) view;
            for (int i = 0; i < group.getChildCount(); i += 1) addTitles(group.getChildAt(i), titles);
        }
    }

    private <T> T onUi(Callable<T> work) throws Exception {
        FutureTask<T> task = new FutureTask<>(work);
        runOnUiThread(task);
        return task.get();
    }
}

package dev.exact.c23;

import android.view.View;
import android.webkit.ConsoleMessage;
import org.robolectric.shadow.api.Shadow;
import org.robolectric.shadows.ShadowWebView;
import org.json.JSONObject;
import static dev.exact.c23.ModernFixture.displayed;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

final class PanesFixture {
    private static ShadowWebView loaded(Panes.Page page, String title) {
        ShadowWebView web = Shadow.extract(page);
        var data = web.getLastLoadDataWithBaseURL();
        assertEquals(Panes.LOCAL + page.path(), data.baseUrl);
        assertTrue(data.data.contains("<title>" + title + "</title>"));
        assertTrue(page.getSettings().getBlockNetworkLoads());
        assertFalse(page.getSettings().getAllowContentAccess());
        assertFalse(page.getSettings().getAllowFileAccess());
        web.getWebViewClient().onPageFinished(page, data.baseUrl);
        return web;
    }

    private static void click(View root, String text) {
        assertTrue(displayed(root, text).performClick());
    }

    private static void reply(View root, ShadowWebView web, String title, String args, String result) {
        click(root, title);
        String script = web.getLastEvaluatedJavascript();
        assertTrue(script, script.contains(args));
        web.getLastEvaluatedJavascriptCallback().onReceiveValue(JSONObject.quote(result));
        displayed(root, result);
    }

    static void exercise(Main main, View root, String contract) {
        Panes panes = main.panes;
        resize((View)root.getParent(), 900, 720);
        displayed(root, "Ready");
        assertSame(panes.reference.getParent(), root.findViewWithTag("reference"));
        if ("form-check".equals(contract)) {
            ShadowWebView reference = loaded(panes.reference, "Plant labels");
            View viewport = root.findViewWithTag("form");
            assertSame(panes.form.getParent(), viewport);
            assertEquals(dp(root, 432), viewport.getWidth(), 1);
            assertEquals(dp(root, 360), viewport.getHeight());
            ShadowWebView web = loaded(panes.form, "Plant labels");
            assertTrue(web.getLastLoadDataWithBaseURL().data.contains("window.postMessage"));
            assertTrue(web.getLastEvaluatedJavascript().contains("event.origin!==location.origin"));
            reply(root, web, "Type Maple", "\"type\",\"name\",\"Maple\"", "Typed");
            reply(root, web, "Preview", "\"click\",\"preview\"", "Clicked");
            web.getWebChromeClient().onConsoleMessage(new ConsoleMessage("exact-notice:Label updated",
                    Panes.LOCAL + "/", 1, ConsoleMessage.MessageLevel.LOG));
            displayed(root, "Label updated");
            reply(root, web, "Read result", "\"read\",\"result\"", "Plant · Maple");
            assertNull(reference.getLastEvaluatedJavascript());
            panes.form.follow("https://other.invalid/elsewhere");
            assertEquals("/", panes.form.path());
            return;
        }
        loaded(panes.reference, "Tide table");
        Panes.Desk desk = panes.article;
        assertSame(desk, root.findViewWithTag("article"));
        assertEquals(dp(root, 567), desk.getWidth(), 1);
        assertEquals(dp(root, 460), desk.getHeight());
        ShadowWebView web = loaded(desk.current(), "Salt marsh");
        assertTrue(web.getLastLoadDataWithBaseURL().data.contains("<style>"));
        displayed(root, "Salt marsh");
        click(root, "Show or hide");
        assertEquals(View.INVISIBLE, desk.current().getVisibility());
        displayed(root, "Article hidden");
        click(root, "Focus article");
        assertEquals(View.VISIBLE, desk.current().getVisibility());
        resize((View)root.getParent(), 900, 720);
        click(root, "Compare snapshot");
        displayed(root, "Snapshot. Compare again to return to the live article.");
        assertNotNull(desk.snapshot.getDrawable());
        click(root, "Compare snapshot");
        displayed(root, "Live article");
        assertNull(desk.snapshot.getDrawable());
        click(root, "Toggle inspection");
        assertEquals(View.VISIBLE, desk.inspector.getVisibility());
        click(root, "Toggle inspection");
        assertEquals(View.GONE, desk.inspector.getVisibility());
        click(root, "Float or dock");
        assertTrue(desk.dialog.isShowing());
        desk.dialog.cancel();
        frames(2);
        displayed(root, "Article docked");
        assertNull(desk.dialog);
        desk.current().follow(Panes.LOCAL + "/shore.html");
        loaded(desk.current(), "Rocky shore");
        assertEquals(2, desk.pages.size());
        desk.current().follow(Panes.LOCAL + "/article.html");
        loaded(desk.current(), "Salt marsh");
        assertTrue(desk.back.performClick());
        loaded(desk.current(), "Rocky shore");
        assertTrue(desk.forward.performClick());
        loaded(desk.current(), "Salt marsh");
        assertTrue(desk.remove.performClick());
        assertEquals(1, desk.pages.size());
        desk.current().follow("https://other.invalid/shore.html");
        assertEquals(1, desk.pages.size());
        assertEquals("/article.html", desk.current().path());
        for (int i = 0; i < 3; i++) desk.add.performClick();
        assertEquals(4, desk.pages.size());
        assertFalse(desk.add.isEnabled());
    }
}

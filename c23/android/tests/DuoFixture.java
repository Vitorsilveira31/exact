package dev.exact.c23;

import android.app.Dialog;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.webkit.WebView;
import android.widget.EditText;
import android.widget.ImageView;
import android.widget.RadioGroup;
import android.widget.ScrollView;
import org.robolectric.shadow.api.Shadow;
import org.robolectric.shadows.ShadowActivity;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

/** Duo Lab runs on a continuous display and receives synthetic postures
 * in tests. Each tab uses the original generated route and bindings. */
final class DuoFixture {
    private static void arrange(View root,int width) {
        resize((View)root.getParent(),width,910);
    }

    private static View find(View root,String id) {
        View v=root.findViewWithTag(id);
        assertNotNull(id,v);
        assertTrue(id,v.isShown());
        return v;
    }

    private static void select(View root,String tab) {
        tap(root,"tab-"+tab);
        arrange(root,420);
        assertTrue(tab,find(root,"tab-"+tab).isSelected());
    }

    private static void fold(Main main,View root) {
        arrange(root,420);
        assertEquals("Fold",label(root,"fold-title"));
        assertEquals("1",label(root,"fact-h"));
        assertEquals("1",label(root,"fact-v"));
        assertEquals("The division region",label(root,"detail-title"));
        View list=find(root,"pane-list"),details=find(root,"pane-detail");
        assertTrue(list.getHeight()>0 && details.getTop()>=list.getHeight());
        assertTrue(find(root,"item-list").getHeight()>0);
        tap(root,"item-2");
        assertEquals("Two postures, no more",label(root,"detail-title"));
        arrange(root,840);
        list=find(root,"pane-list");
        details=find(root,"pane-detail");
        assertEquals(dp(root,420),list.getWidth());
        assertEquals(dp(root,420),details.getWidth());
        assertEquals(list.getWidth(),details.getLeft());
        assertEquals("Two postures, no more",label(root,"detail-title"));
        Native.duoSegments(2,1);
        main.refreshRows();
        arrange(root,600);
        assertEquals("2",label(root,"fact-h"));
        assertEquals(dp(root,300),find(root,"pane-list").getWidth());
        assertEquals(dp(root,300),find(root,"pane-detail").getLeft());
        Native.duoSegments(1,2);
        main.refreshRows();
        arrange(root,600);
        assertEquals("2",label(root,"fact-v"));
        list=find(root,"pane-list");
        details=find(root,"pane-detail");
        assertTrue(list.getHeight()>0 && details.getHeight()>0);
        assertEquals(list.getHeight(),details.getTop());
        Native.duoSegments(1,1);
        main.refreshRows();
    }

    private static void note(Main main,View root) {
        select(root,"combos");
        tap(root,"open-note");
        arrange(root,420);
        assertNull(root.findViewWithTag("tab-bar"));
        assertEquals("Note",label(root,"note-title"));
        View sheet=find(root,"note-sheet");
        assertEquals(dp(root,400),sheet.getHeight());
        EditText title=(EditText)find(root,"note-title-input");
        assertTrue(title.requestFocus());
        title.setText("Trip");
        EditText body=(EditText)find(root,"note-textarea");
        assertTrue(body.requestFocus());
        body.setText("Spans\ntwo lines");
        assertEquals("editing",label(root,"note-state"));
        tap(root,"note-dismiss");
        assertEquals("idle",label(root,"note-state"));
        View handle=find(root,"sheet-handle");
        touch(handle,MotionEvent.ACTION_DOWN,12,4);
        touch(handle,MotionEvent.ACTION_MOVE,12,184);
        touch(handle,MotionEvent.ACTION_UP,12,204);
        arrange(root,420);
        assertEquals(dp(root,200),sheet.getHeight());
        arrange(root,840);
        assertEquals("Trip",label(root,"note-title-input"));
        assertEquals("Spans\ntwo lines",label(root,"note-textarea"));
        tap(root,"note-back");
        arrange(root,420);
        find(root,"combos-title");
        find(root,"tab-bar");
        tap(root,"open-geometry");
        arrange(root,420);
        View route=find(root,"screen-sa-geometry"),tile=find(root,"sa-geometry-units");
        assertEquals(route.getWidth()/2,tile.getWidth());
        assertEquals(route.getHeight()/10,tile.getHeight());
        tap(root,"sa-geometry-measure");
        assertTrue(label(root,"sa-geometry-window").contains("Label in box"));
        main.onBackPressed();
        tap(root,"open-edge-art");
        arrange(root,420);
        ImageView hero=(ImageView)find(root,"sa-art-hero");
        assertTrue(hero.getDrawable() instanceof android.graphics.drawable.BitmapDrawable);
        assertEquals(dp(root,200),hero.getHeight());
        main.onBackPressed();
    }

    // Guide modules do not always have a testId. Look up the active control,
    // skipping the other tabs and the previous routes.
    private static <T extends View> T visible(View view, Class<T> type) {
        if (view.getVisibility()!=View.VISIBLE) return null;
        if (type.isInstance(view)) return type.cast(view);
        if (view instanceof ViewGroup) {
            ViewGroup parent=(ViewGroup)view;
            for (int j=0;j<parent.getChildCount();j++) {
                T match=visible(parent.getChildAt(j),type);
                if (match!=null) return match;
            }
        }
        return null;
    }

    private static void guides(Main main,View root) {
        tap(root,"open-native-views");
        arrange(root,420);
        WebView guest=(WebView)find(root,"sa-native-web");
        assertTrue(guest.getSettings().getBlockNetworkLoads());
        assertFalse(guest.getSettings().getAllowFileAccess());
        assertFalse(guest.getSettings().getAllowContentAccess());
        RadioGroup list=visible(find(root,"sa-native-list"),RadioGroup.class);
        assertNotNull(list);
        assertTrue(list.getChildAt(3).performClick());
        assertEquals(list.getChildAt(3).getId(),list.getCheckedRadioButtonId());
        tap(root,"sa-native-toggle");
        assertEquals("Extend reach",label(root,"sa-native-toggle"));
        main.onBackPressed();

        tap(root,"open-scroll-owner");
        arrange(root,420);
        assertNotNull(visible(root,EditText.class));
        RadioGroup owner=visible(root,RadioGroup.class);
        assertNotNull(owner);
        assertTrue(owner.getChildAt(1).performClick());
        assertNull(visible(root,EditText.class));
        find(root,"summary");
        main.onBackPressed();

        tap(root,"open-split-search");
        tap(root,"open-cards");
        arrange(root,420);
        EditText query=visible(root,EditText.class);
        assertNotNull(query);
        query.setText("a & b");
        assertEquals("Search: a & b",label(root,"split-search-text"));
        RadioGroup switcher=visible(root,RadioGroup.class);
        assertNotNull(switcher);
        assertTrue(switcher.getChildAt(1).performClick());
        assertNull(visible(root,EditText.class));
        find(root,"summary");
        assertTrue(switcher.getChildAt(0).performClick());
        assertEquals("a & b",visible(root,EditText.class).getText().toString());
        main.onBackPressed();
        find(root,"open-cards");
        main.onBackPressed();
    }

    private static void keyboard(Main main,View root) {
        select(root,"keyboard");
        tap(root,"keyboard-open-editor");
        arrange(root,420);
        EditText editor=(EditText)find(root,"keyboard-editor");
        editor.setText("Local draft");
        tap(root,"keyboard-dismiss-back");
        tap(root,"keyboard-open-editor");
        assertEquals("Local draft",label(root,"keyboard-editor"));
        tap(root,"keyboard-dismiss-back");
        tap(root,"keyboard-open-form");
        arrange(root,420);
        tap(root,"keyboard-focus-last");
        assertTrue(find(root,"keyboard-last").isFocused());
        tap(root,"keyboard-focus-first");
        assertTrue(find(root,"keyboard-first").isFocused());
        tap(root,"keyboard-form-done");
        main.onBackPressed();
        tap(root,"keyboard-open-search");
        arrange(root,420);
        EditText field=(EditText)find(root,"keyboard-search-field");
        assertTrue(field.requestFocus());
        field.setText("Local query");
        field.clearFocus();
        main.onBackPressed();
        find(root,"keyboard-checks");
    }

    private static void panes(View root) {
        select(root,"panes");
        assertEquals("Responsive layout",label(root,"panes-policy"));
        EditText draft=(EditText)find(root,"panes-workspace-draft");
        draft.setText("local");
        assertEquals("local",label(root,"panes-workspace-echo"));
        tap(root,"panes-workspace-increment");
        assertEquals("1",label(root,"panes-workspace-count"));
        assertEquals("0",label(root,"panes-activity-count"));
        View workspace=find(root,"panes-workspace-pane");
        View activity=find(root,"panes-activity-pane");
        assertTrue(workspace.getHeight()>0 && activity.getTop()>=workspace.getHeight());
        arrange(root,840);
        assertTrue(workspace.getWidth()>0 && activity.getLeft()>=workspace.getWidth());
        Dialog cancel=open(root,"panes-workspace-clear");
        tap(cancel.getWindow().getDecorView(),"panes-workspace-cancel");
        assertEquals("local",label(root,"panes-workspace-echo"));
        Dialog clear=open(root,"panes-workspace-clear");
        tap(clear.getWindow().getDecorView(),"panes-workspace-confirm");
        assertEquals("",label(root,"panes-workspace-echo"));
        tap(root,"panes-next");
        find(root,"pushed-back");
        tap(root,"pushed-back");
        find(root,"panes-next");
    }

    static void exercise(Main main,View root) {
        fold(main,root);
        select(root,"images");
        assertEquals("Images",label(root,"images-title"));
        select(root,"reflow");
        assertEquals("Reflow",label(root,"reflow-title"));
        assertEquals("Feed",label(root,"feed-title"));
        View doc=find(root,"document");
        int narrow=doc.getHeight();
        assertTrue(narrow>dp(root,1000));
        arrange(root,840);
        assertTrue(doc.getHeight()>0 && doc.getHeight()<narrow);
        find(root,"feed-200");
        note(main,root);
        guides(main,root);
        keyboard(main,root);
        panes(root);
        select(root,"arrangement");
        assertEquals("Arrangement",label(root,"arrangement-1-title"));
        ScrollView first=(ScrollView)find(root,"arrangement-1-primary");
        ScrollView second=(ScrollView)find(root,"arrangement-1-secondary");
        first.scrollTo(0,dp(root,160));
        assertTrue(first.getScrollY()>0);
        assertEquals(0,second.getScrollY());
        find(root,"arrangement-1-primary-row-150");
        tap(root,"arrangement-1-next");
        assertEquals("Arrangement 2",label(root,"arrangement-2-title"));
        main.onBackPressed();
        assertEquals("Arrangement",label(root,"arrangement-1-title"));
        select(root,"fold");
        assertEquals("Two postures, no more",label(root,"detail-title"));
        ShadowActivity host=Shadow.extract(main);
        assertNull(host.getNextStartedActivity());
    }
}

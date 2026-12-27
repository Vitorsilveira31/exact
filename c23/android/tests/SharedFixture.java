package dev.exact.c23;

import android.view.View;
import android.widget.ImageView;
import java.io.IOException;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

final class SharedFixture {
    private static void layout(View root) {
        resize((View)root.getParent(), 416, 840);
        root.getViewTreeObserver().dispatchOnPreDraw();
    }

    private static void press(View root, String tag) {
        tap(root, tag);
        layout(root);
    }

    private static Shared.Photo photo(View root, String id, String file) {
        Shared.Photo image = root.findViewWithTag(id);
        assertNotNull(id, image);
        assertEquals("assets/" + file + ".jpg", image.path);
        assertNotNull(image.getDrawable());
        assertTrue(id, image.getHeight() > 0 && image.getWidth() > 0);
        return image;
    }

    private static void portal(View root, Video media, String name, String card, String detail,
                               String open, String back, String remove) throws IOException {
        String counter = name + "-count";
        View column = root.findViewWithTag(name);
        assertNotNull(column);
        assertSame(root.findViewWithTag(card), column.getParent());
        Player player = root.findViewWithTag(name + "-video");
        assertTrue(player.getHeight() > 0);
        Video.Decoder decoder = media.decoder;
        assertTrue(decoder.clip.getSize() > 400000);
        decoder.prepared.onPrepared(decoder);
        assertTrue(decoder.loop);
        assertEquals(0f, decoder.volume, 0);
        assertTrue(decoder.active);
        decoder.position = 2750;
        press(root, counter);
        assertEquals("Count 1", label(root, counter));
        press(root, open);
        assertSame(root.findViewWithTag(detail), column.getParent());
        assertSame(player, root.findViewWithTag(name + "-video"));
        frames(42);
        assertSame(decoder, media.decoder);
        assertEquals(2750, player.getCurrentPosition());
        assertTrue(decoder.active);
        assertEquals("Count 1", label(root, counter));
        press(root, back);
        assertSame(root.findViewWithTag(card), column.getParent());
        assertSame(decoder, media.decoder);
        assertEquals("Count 1", label(root, counter));
        assertFalse(decoder.released);
        press(root, remove);
        assertTrue(decoder.released);
        assertNull(root.findViewWithTag(counter));
        press(root, remove);
        assertNotSame(decoder, media.decoder);
        assertEquals("Count 0", label(root, counter));
    }

    static void exercise(View root, Video media) throws IOException {
        layout(root);
        assertNull(media.decoder);
        assertNull(root.findViewWithTag("player-video"));
        assertTrue(root.findViewWithTag("tab-grid").isSelected());
        Shared.Photo thumb = photo(root, "thumb-p1", "north-shore");
        assertEquals(ImageView.ScaleType.CENTER_CROP, thumb.getScaleType());
        assertTrue(thumb.getWidth() < root.getWidth() / 2);
        assertTrue(thumb.getWidth() > root.getWidth() / 3);
        render(thumb);
        press(root, "open-p1");
        Shared.Photo large = photo(root, "large", "north-shore");
        assertEquals(ImageView.ScaleType.FIT_CENTER, large.getScaleType());
        assertTrue(large.getHeight() > thumb.getHeight());
        frames(4);
        press(root, "close");
        frames(38);
        assertEquals(1f, thumb.getScaleX(), .001f);
        press(root, "open-p1");
        press(root, "ahead-n");
        photo(root, "large", "winter-ridge");
        press(root, "prev");
        photo(root, "large", "alpine-water");
        press(root, "close");
        press(root, "tab-list");
        Lists list = root.findViewWithTag("long");
        assertTrue(list.rows.getChildCount() > 1 && list.rows.getChildCount() < 20);
        photo(root, "rowthumb-p1", "north-shore");
        press(root, "row-p1");
        press(root, "ahead-n");
        photo(root, "large", "ochre-dunes");
        press(root, "close");
        assertTrue(list.port.getScrollY() > 0);
        photo(root, "rowthumb-p26", "ochre-dunes");
        list.port.scrollTo(0, list.rows.getHeight());
        press(root, "row-p200");
        press(root, "back-n");
        photo(root, "large", "north-shore");
        press(root, "close");
        photo(root, "rowthumb-p175", "north-shore");
        press(root, "tab-cards");
        press(root, "card-c2");
        render(root.findViewWithTag("card-detail"));
        press(root, "close-card");
        press(root, "tab-tasks");
        View task = root.findViewWithTag("task-t2");
        press(root, "task-t2");
        assertNotSame(task, root.findViewWithTag("task-t2"));
        assertEquals("Undo Charge batteries", root.findViewWithTag("task-t2").getContentDescription());
        press(root, "task-t2");
        assertEquals("Finish Charge batteries", root.findViewWithTag("task-t2").getContentDescription());
        press(root, "tab-zoom");
        press(root, "zoom-open-p6");
        photo(root, "zoom-large", "last-light");
        press(root, "zoom-close");
        press(root, "tab-routes");
        press(root, "go-camera");
        assertNotNull(root.findViewWithTag("camera"));
        frames(16);
        press(root, "camera-close");
        press(root, "go-detail");
        frames(18);
        press(root, "go-scanner");
        assertNotNull(root.findViewWithTag("scanner"));
        press(root, "route-back");
        assertNotNull(root.findViewWithTag("detail"));
        press(root, "route-back");
        press(root, "go-plain");
        assertNotNull(root.findViewWithTag("plain"));
        press(root, "route-back");
        press(root, "tab-player");
        portal(root, media, "player", "card-player", "detail-player", "player-open", "watch-back", "player-remove");
        press(root, "tab-flight");
        portal(root, media, "flier", "flight-card", "flight-detail", "flight-open", "flight-back", "flight-remove");
        assertNull(root.findViewWithTag("player"));
    }
}

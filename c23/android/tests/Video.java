package dev.exact.c23;

import android.app.Dialog;
import android.media.MediaDataSource;
import android.media.MediaPlayer;
import android.view.View;
import android.view.ViewGroup;
import android.view.inputmethod.EditorInfo;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.Spinner;
import android.widget.TextView;
import org.robolectric.android.controller.ActivityController;
import org.robolectric.shadows.ShadowDialog;

import java.io.IOException;
import java.nio.charset.StandardCharsets;

import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

// Exercise the actual Activity and Player with a deterministic decoder.
// Never give any local media or URL to a device or framework data source.
final class Video implements Player.Factory {
    private Decoder decoder;

    @Override public MediaPlayer create() {
        decoder = new Decoder();
        return decoder;
    }

    private static final class Decoder extends MediaPlayer {
        MediaDataSource clip;
        String url;
        int position, seeks;
        boolean active, loop, released;
        float volume;
        OnPreparedListener prepared;
        OnErrorListener failed;

        @Override public void setDataSource(MediaDataSource data) { clip = data; }
        @Override public void setDataSource(String source) { url = source; }
        @Override public void setOnPreparedListener(OnPreparedListener l) { prepared = l; }
        @Override public void setOnErrorListener(OnErrorListener l) { failed = l; }
        @Override public void prepareAsync() {}
        @Override public void setVolume(float left, float right) { volume = left; }
        @Override public void setLooping(boolean value) { loop = value; }
        @Override public boolean isPlaying() { return active; }
        @Override public void start() { active = true; }
        @Override public void pause() { active = false; }
        @Override public void seekTo(long target, int kind) { position = (int) target; seeks++; }
        @Override public int getCurrentPosition() { return position; }
        @Override public int getDuration() { return clip == null ? 80000 : 10000; }
        @Override public void release() { released = true; super.release(); }
    }

    private static String text(View root, String tag, int index) {
        ViewGroup group = root.findViewWithTag(tag);
        return ((TextView) group.getChildAt(index)).getText().toString();
    }

    void exercise(ActivityController<Main> activity, View root) throws IOException {
        View page = (View) root.getParent();
        resize(page, 420, 900);
        Player video = root.findViewWithTag("video");
        assertNotNull(video);
        assertEquals("An animated color study", video.getContentDescription());
        assertNotNull(decoder.clip);
        assertTrue(decoder.clip.getSize() > 400000);
        byte[] magic = new byte[4];
        assertEquals(4, decoder.clip.readAt(4, magic, 0, 4));
        assertEquals("ftyp", new String(magic, StandardCharsets.US_ASCII));
        assertEquals(-1, decoder.clip.readAt(decoder.clip.getSize(), magic, 0, 4));
        decoder.prepared.onPrepared(decoder);
        assertTrue(decoder.active);
        assertTrue(decoder.loop);
        assertEquals(0f, decoder.volume, 0);
        Decoder initial = decoder;
        int height = video.getHeight();
        decoder.position = 2500;
        frames(18);
        assertEquals("0:02", text(root, "progress", 0));
        assertEquals("-0:08", text(root, "progress", 2));
        assertEquals(.25f, root.findViewWithTag("progress-fill").getScaleX(), .001f);
        tap(root, "toggle");
        assertFalse(decoder.active);
        assertEquals("Play", text(root, "toggle", 0));
        video.start();
        assertEquals("Pause", text(root, "toggle", 0));
        video.pause();
        assertFalse(decoder.active);
        tap(root, "toggle");
        assertTrue(decoder.active);
        EditText note = root.findViewWithTag("note");
        note.requestFocus();
        note.setText("Férias");
        resize(page, 420, 580);
        assertSame(initial, decoder);
        assertSame(video, root.findViewWithTag("video"));
        assertTrue(height + " → " + video.getHeight(), video.getHeight() < height);
        assertTrue(decoder.active);
        note.onEditorAction(EditorInfo.IME_ACTION_DONE);
        assertTrue(root.findViewWithTag("done").isFocused());
        resize(page, 420, 900);
        assertEquals(height, video.getHeight());
        tap(root, "fullscreen");
        Dialog dialog = ShadowDialog.getLatestDialog();
        assertTrue(dialog.isShowing());
        dialog.cancel();
        frames(3);
        assertFalse(dialog.isShowing());
        assertSame(initial, decoder);
        assertTrue(decoder.active);
        Spinner picker = root.findViewWithTag("source");
        assertEquals(3, picker.getCount());
        picker.setSelection(1);
        frames(4);
        assertTrue(initial.released);
        assertTrue(decoder.url.startsWith("https://"));
        assertTrue(decoder.url.endsWith(".mp4"));
        assertEquals("A sample video clip", video.getContentDescription());
        decoder.prepared.onPrepared(decoder);
        decoder.position = 20000;
        frames(18);
        tap(root, "forward");
        frames(8);
        tap(root, "forward");
        assertEquals("0:40", text(root, "progress", 0));
        frames(28);
        assertEquals(0, decoder.seeks);
        frames(14);
        assertEquals(1, decoder.seeks);
        assertEquals(40000, decoder.position);
        tap(root, "back");
        assertEquals("0:30", text(root, "progress", 0));
        tap(root, "rewind");
        assertEquals(0, decoder.position);
        tap(root, "rewind");
        assertEquals(1, decoder.position);
        decoder.failed.onError(decoder, 1, -1004);
        frames(2);
        assertTrue(label(root, "video-error").contains("-1004"));
        picker.setSelection(2);
        frames(3);
        assertTrue(decoder.url.endsWith(".m3u8"));
        assertNull(root.findViewWithTag("video-error"));
        picker.setSelection(0);
        frames(3);
        assertNotNull(decoder.clip);
        decoder.prepared.onPrepared(decoder);
        resize(page, 1024, 768);
        LinearLayout header = (LinearLayout) ((ViewGroup) root).getChildAt(0);
        assertEquals(LinearLayout.HORIZONTAL, header.getOrientation());
        assertEquals("Férias", note.getText().toString());
        activity.pause();
        assertFalse(decoder.active);
        activity.resume();
        assertTrue(decoder.active);
    }
}

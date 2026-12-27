package dev.exact.c23;

import android.app.Activity;
import android.content.ClipData;
import android.content.Intent;
import android.media.MediaPlayer;
import android.media.PlaybackParams;
import android.net.Uri;
import android.os.SystemClock;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.widget.SeekBar;
import java.io.ByteArrayOutputStream;
import java.util.ArrayList;
import java.util.List;
import org.robolectric.shadow.api.Shadow;
import org.robolectric.shadows.ShadowActivity;
import org.robolectric.shadows.ShadowContentResolver;
import static dev.exact.c23.Widgets.*;
import static dev.exact.c23.LoopbackFixture.await;
import static org.junit.Assert.*;

/** Simulate silent local tracks, decoder callbacks and Android's document
 * picker. Test providers do not grant access to any files on the machine. */
final class PlaylistFixture implements Playlist.Resolver, Player.Factory {
    private static final String[] NAMES = {"One.wav","Two.mp3","Three.mp4"};
    private final List<String> selected = new ArrayList<>();
    private Decoder decoder;

    @Override public Playlist.Track open(Main main, Uri uri) {
        assertEquals("fixture", uri.getAuthority());
        int index=Integer.parseInt(uri.getLastPathSegment());
        String name=NAMES[index];
        selected.add(name);
        return new Playlist.Track(name,name.substring(name.length()-3).toUpperCase(java.util.Locale.ROOT),1024) {
            @Override void attach(MediaPlayer player) { ((Decoder)player).track=index; }
            @Override public void close() {}
        };
    }

    @Override public MediaPlayer create() { return decoder=new Decoder(); }

    private static class Decoder extends MediaPlayer {
        int track=-1, time;
        float volume, speed=1;
        boolean playing, released;
        OnPreparedListener prepared;
        OnCompletionListener ended;
        OnSeekCompleteListener sought;
        OnErrorListener error;
        @Override public void setDataSource(String path) { fail("Unexpected remote source"); }
        @Override public void setOnPreparedListener(OnPreparedListener callback) { prepared=callback; }
        @Override public void setOnCompletionListener(OnCompletionListener callback) { ended=callback; }
        @Override public void setOnSeekCompleteListener(OnSeekCompleteListener callback) { sought=callback; }
        @Override public void setOnErrorListener(OnErrorListener callback) { error=callback; }
        @Override public void prepareAsync() {}
        @Override public void setVolume(float left,float right) { volume=left; }
        @Override public void setLooping(boolean loop) {}
        @Override public void setPlaybackParams(PlaybackParams params) { speed=params.getSpeed(); }
        @Override public void start() { playing=true; }
        @Override public boolean isPlaying() { return playing; }
        @Override public void pause() { playing=false; }
        @Override public void seekTo(long target,int kind) { time=(int)target; }
        @Override public int getCurrentPosition() { return time; }
        @Override public int getDuration() { return 80000; }
        @Override public void release() { released=true; super.release(); }
    }

    private static void key(Main main, int code, int flags) {
        long t=SystemClock.uptimeMillis();
        assertTrue(KeyEvent.keyCodeToString(code),main.dispatchKeyEvent(
                new KeyEvent(t,t,KeyEvent.ACTION_DOWN,code,0,flags)));
    }

    private static void layout(View root) {
        resize((View)root.getParent(),940,780);
    }

    private void drag(View grip,int action,int distance) {
        int[] loc=new int[2];
        grip.getLocationOnScreen(loc);
        long now=SystemClock.uptimeMillis();
        MotionEvent e=MotionEvent.obtain(now,now,action,loc[0]+10,
                loc[1]+10+distance*grip.getResources().getDisplayMetrics().density,0);
        e.offsetLocation(-loc[0],-loc[1]);
        grip.dispatchTouchEvent(e);
        e.recycle();
    }

    void exercise(Main main,View root) throws Exception {
        ShadowActivity host=Shadow.extract(main);
        var choose=host.getNextStartedActivityForResult();
        assertEquals(Playlist.OPEN,choose.requestCode);
        assertEquals(Intent.ACTION_OPEN_DOCUMENT,choose.intent.getAction());
        assertTrue(choose.intent.getBooleanExtra(Intent.EXTRA_ALLOW_MULTIPLE,false));
        assertTrue(choose.intent.getBooleanExtra(Intent.EXTRA_LOCAL_ONLY,false));
        assertTrue(selected.isEmpty());
        ClipData files=ClipData.newRawUri("playlist",Uri.parse("content://fixture/0"));
        for (int j=1;j<=2;j++) files.addItem(new ClipData.Item(Uri.parse("content://fixture/"+j)));
        Intent result=new Intent();
        result.setClipData(files);
        main.onActivityResult(Playlist.OPEN,Activity.RESULT_OK,result);
        await(() -> decoder!=null);
        assertEquals(List.of(NAMES),selected);
        assertEquals(0,decoder.track);
        decoder.prepared.onPrepared(decoder);
        layout(root);
        assertFalse(decoder.playing);
        assertEquals("One",label(root,"title"));
        assertEquals("One — Player",main.getTitle());
        assertNotNull(root.findViewWithTag("audio"));
        assertTrue(root.findViewWithTag("play-0").getWidth()>0);
        assertEquals(80,((SeekBar)root.findViewWithTag("timeline")).getMax());
        tap(root,"toggle");
        assertTrue(decoder.playing);
        tap(root,"mute");
        assertEquals(0,decoder.volume,0);
        key(main,KeyEvent.KEYCODE_M,KeyEvent.META_CTRL_ON);
        assertEquals(1,decoder.volume,0);
        key(main,KeyEvent.KEYCODE_K,KeyEvent.META_CTRL_ON);
        frames(2);
        assertEquals(1.25f,decoder.speed,0);
        key(main,KeyEvent.KEYCODE_5,0);
        assertEquals(40000,decoder.time);
        decoder.sought.onSeekComplete(decoder);
        tap(root,"mark");
        tap(root,"ahead10");
        assertEquals(50000,decoder.time);
        decoder.sought.onSeekComplete(decoder);
        tap(root,"go-to-mark");
        assertEquals(40000,decoder.time);
        decoder.sought.onSeekComplete(decoder);

        tap(root,"save-playlist");
        var save=host.getNextStartedActivityForResult();
        assertEquals(DocumentSave.SAVE,save.requestCode);
        assertEquals("Playlist.m3u8",save.intent.getStringExtra(Intent.EXTRA_TITLE));
        ShadowContentResolver resolver=Shadow.extract(main.getContentResolver());
        ByteArrayOutputStream output=new ByteArrayOutputStream();
        Uri destination=Uri.parse("content://fixture/playlist");
        resolver.registerOutputStream(destination,output);
        main.onActivityResult(DocumentSave.SAVE,Activity.RESULT_OK,new Intent().setData(destination));
        await(() -> output.size()>0);
        assertEquals("One.wav\nTwo.mp3\nThree.mp4\n",output.toString("UTF-8"));
        layout(root);
        tap(root,"move-1");
        layout(root);
        tap(root,"first-1");
        layout(root);
        assertEquals("One",label(root,"title"));
        assertNotNull(root.findViewWithTag("undo-order"));
        tap(root,"undo-order");
        tap(root,"redo-order");
        tap(root,"restore-order");
        layout(root);
        View grip=root.findViewWithTag("move-0");
        drag(grip,MotionEvent.ACTION_DOWN,0);
        drag(grip,MotionEvent.ACTION_MOVE,100);
        drag(grip,MotionEvent.ACTION_UP,100);
        layout(root);
        assertNotNull(root.findViewWithTag("restore-order"));
        tap(root,"restore-order");
        key(main,KeyEvent.KEYCODE_MOVE_END,0);
        layout(root);
        assertTrue(root.findViewWithTag("play-2").isFocused());
        Decoder first=decoder;
        tap(root,"play-2");
        assertTrue(first.released);
        assertEquals(2,decoder.track);
        decoder.prepared.onPrepared(decoder);
        layout(root);
        assertEquals("Three",label(root,"title"));
        View video=root.findViewWithTag("video");
        int small=video.getHeight();
        assertTrue(small>0);
        tap(root,"expand");
        layout(root);
        assertTrue(video.getHeight()>small);
        key(main,KeyEvent.KEYCODE_ESCAPE,0);
        assertNotNull(root.findViewWithTag("queue"));
        tap(root,"stop-at-end");
        decoder.playing=false;
        decoder.ended.onCompletion(decoder);
        assertEquals("Finished",label(root,"status"));
        tap(root,"next");
        assertEquals(0,decoder.track);
        decoder.error.onError(decoder,1,0);
        frames(3);
        assertEquals("Cannot play this track",label(root,"status"));
    }
}

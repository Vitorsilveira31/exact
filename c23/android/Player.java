package dev.exact.c23;

import android.app.Dialog;
import android.content.Context;
import android.graphics.Color;
import android.graphics.Matrix;
import android.graphics.SurfaceTexture;
import android.media.MediaDataSource;
import android.media.MediaPlayer;
import android.view.Surface;
import android.view.TextureView;
import android.view.Window;
import android.view.WindowInsets;
import android.widget.FrameLayout;
import android.widget.MediaController;
import java.io.IOException;

import static android.view.ViewGroup.LayoutParams.MATCH_PARENT;
import static dev.exact.c23.Native.decode;

// MediaPlayer owns playback. C owns the selected source, pending seeks,
// playback state and labels. The decoder survives page and keyboard resizes.
final class Player extends FrameLayout implements MediaController.MediaPlayerControl,
        TextureView.SurfaceTextureListener {
    interface Factory { MediaPlayer create(); }
    private static final int PLAY = 1, PAUSE = 2, ERROR = 3, TIME = 4, DURATION = 5, FULLSCREEN = 6;
    private static final int LOADED_METADATA = 7;
    private static final int ENDED = 8, RATE_CHANGE = 9;
    private final int node;
    private final Factory factory;
    private final Runnable refresh;
    private final TextureView texture;
    private final Runnable tick = this::report;
    private MediaController controls;
    private Dialog dialog;
    private MediaPlayer player;
    private Surface surface;
    private boolean ready, active, paused, muted, loop, cover, destroyed, interactive;
    private int videoWidth, videoHeight, seek;
    private String source = "";
    private final Playlist playlist;
    private String revision = "";
    private float volume = 1, speed = 1, applied = 1;

    Player(Context context, int node, Factory factory, Runnable refresh) {
        super(context);
        this.node = node;
        this.factory = factory;
        this.refresh = refresh;
        playlist = ((Main)context).playlist;
        texture = new TextureView(context);
        texture.setOpaque(false);
        texture.setSurfaceTextureListener(this);
        texture.setOnClickListener(v -> toggleControls());
        texture.addOnLayoutChangeListener((v, l, t, r, b, ol, ot, or, ob) -> fit());
        addView(texture, MATCH_PARENT, MATCH_PARENT);
        setOnClickListener(v -> toggleControls());
        setFocusable(true);
    }

    private void toggleControls() {
        if (!ready || !interactive) return;
        if (controls == null) {
            controls = new MediaController(getContext());
            controls.setMediaPlayer(this);
            controls.setAnchorView(texture);
        }
        if (controls.isShowing()) controls.hide();
        else controls.show();
    }

    private void hideControls() {
        if (controls != null) controls.hide();
        controls = null;
    }

    private void fit() {
        float w = texture.getWidth(), h = texture.getHeight();
        if (w <= 0 || h <= 0 || videoWidth <= 0 || videoHeight <= 0) return;
        float sx = w / videoWidth, sy = h / videoHeight;
        float scale = cover ? Math.max(sx, sy) : Math.min(sx, sy);
        Matrix matrix = new Matrix();
        matrix.setScale(scale / sx, scale / sy, w * .5f, h * .5f);
        texture.setTransform(matrix);
    }

    private static final class Embedded extends MediaDataSource {
        private final byte[] bytes;
        Embedded(byte[] bytes) { this.bytes = bytes; }

        @Override public int readAt(long position, byte[] dest, int offset, int length) {
            if (position < 0 || position >= bytes.length) return -1;
            int count = Math.min(length, bytes.length - (int) position);
            System.arraycopy(bytes, (int) position, dest, offset, count);
            return count;
        }
        @Override public long getSize() { return bytes.length; }
        @Override public void close() {}
    }

    private void event(int kind, double value, String error) {
        if (destroyed) return;
        Native.clock();
        if (Native.videoEvent(node, kind, value, error) != 0) refresh.run();
    }

    private void report() {
        if (!ready || !active) return;
        event(TIME, getCurrentPosition() / 1000.0, null);
        if (isPlaying()) postDelayed(tick, 250);
    }

    private void close() {
        removeCallbacks(tick);
        hideControls();
        setKeepScreenOn(false);
        ready = false;
        MediaPlayer old = player;
        player = null;
        if (old != null) old.release();
        texture.setVisibility(INVISIBLE);
    }

    private void error(MediaPlayer current, String message) {
        if (current != player) return;
        close();
        // A data source can fail synchronously inside Main.refresh().
        post(() -> {
            if (player == null) event(ERROR, 0, message);
        });
    }

    private void open() {
        close();
        applied = 1;
        MediaPlayer next = factory.create();
        player = next;
        next.setOnErrorListener((p, what, extra) -> {
            error(p, "Cannot play video (" + what + ", " + extra + ")");
            return true;
        });
        next.setOnVideoSizeChangedListener((p, width, height) -> {
            if (p != player) return;
            videoWidth = width;
            videoHeight = height;
            fit();
        });
        next.setOnPreparedListener(p -> {
            if (p != player) return;
            ready = true;
            p.setLooping(loop);
            float level = muted ? 0 : volume;
            p.setVolume(level, level);
            if (seek > 0) p.seekTo(seek, MediaPlayer.SEEK_CLOSEST);
            event(DURATION, getDuration() / 1000.0, null);
            if (playlist == null) event(LOADED_METADATA, getDuration() / 1000.0, null);
            playback();
        });
        next.setOnCompletionListener(p -> {
            if (p == player && !loop) event(playlist == null ? PAUSE : ENDED, 0, null);
        });
        next.setOnSeekCompleteListener(p -> {
            if (p == player && ready) event(TIME, getCurrentPosition() / 1000.0, null);
        });
        try {
            if (playlist != null) playlist.attach(source,next);
            else {
                byte[] bytes = Native.asset(node);
                if (bytes != null) next.setDataSource(new Embedded(bytes));
                else if (source.startsWith("https://")) next.setDataSource(source);
                else throw new IOException("Missing source");
            }
            texture.setVisibility(VISIBLE);
            if (surface != null) next.setSurface(surface);
            next.prepareAsync();
        } catch (IOException | IllegalArgumentException | IllegalStateException | SecurityException e) {
            error(next, "Cannot open video");
        }
    }

    void update(Forma forma) {
        String path = decode(Native.text(node));
        paused = "true".equals(forma.prop(node, "paused"));
        loop = "true".equals(forma.prop(node, "loop"));
        muted = "true".equals(forma.prop(node, "muted"));
        if (playlist != null) {
            volume = Math.min(1,Math.max(0,Forma.number(forma.prop(node,"volume"))));
            speed = Math.min(2,Math.max(.75f,Forma.number(forma.prop(node,"playbackRate"))));
        }
        interactive = "true".equals(forma.prop(node, "controls"));
        boolean crop = "cover".equals(forma.prop(node, "object-fit"));
        if (cover != crop) {
            cover = crop;
            fit();
        }
        int ms = Math.round(Forma.number(forma.prop(node, "currentTime")) * 1000);
        String load = forma.prop(node,"playback");
        if (!source.equals(path) || !revision.equals(load)) {
            source = path;
            revision = load;
            seek = ms;
            open();
        } else if (ms != seek) {
            seek = ms;
            if (ready) player.seekTo(ms, MediaPlayer.SEEK_CLOSEST);
        }
        if (playlist != null && ready) {
            float level = muted ? 0 : volume;
            player.setVolume(level,level);
        }
        playback();
    }

    void hide(boolean removed) {
        if (removed && player != null) {
            close();
            source = "";
        } else playback();
    }

    void active(boolean resumed) {
        active = resumed;
        if (!active) hideControls();
        playback();
    }

    private void playback() {
        if (!ready) return;
        boolean play = active && !paused && isShown();
        boolean changed = play != player.isPlaying();
        // setPlaybackParams can start a prepared player. Defer it until
        // playback is requested, including after a lifecycle pause.
        if (playlist != null && play && speed != applied) {
            MediaPlayer current = player;
            try {
                player.setPlaybackParams(new android.media.PlaybackParams().allowDefaults().setSpeed(speed));
                applied = speed;
                post(() -> { if (current == player) event(RATE_CHANGE,applied,null); });
            } catch (IllegalArgumentException | IllegalStateException unsupported) {
                post(() -> { if (current == player) event(ERROR,0,"playbackRate"); });
            }
        }
        if (!changed) return;
        removeCallbacks(tick);
        setKeepScreenOn(play);
        if (play) {
            if (!player.isPlaying()) player.start();
            postDelayed(tick, 250);
        } else player.pause();
    }

    @Override public void onVisibilityAggregated(boolean visible) {
        super.onVisibilityAggregated(visible);
        playback();
    }

    void fullscreen() {
        if (dialog != null || destroyed) return;
        hideControls();
        dialog = new Dialog(getContext(), android.R.style.Theme_Material_NoActionBar_Fullscreen);
        Window window = dialog.getWindow();
        window.setDecorFitsSystemWindows(false);
        FrameLayout screen = new FrameLayout(getContext());
        screen.setBackgroundColor(Color.BLACK);
        screen.setKeepScreenOn(true);
        removeView(texture);
        screen.addView(texture, MATCH_PARENT, MATCH_PARENT);
        dialog.setContentView(screen);
        dialog.setOnDismissListener(d -> {
            hideControls();
            dialog = null;
            if (destroyed) return;
            screen.removeView(texture);
            addView(texture, MATCH_PARENT, MATCH_PARENT);
            event(FULLSCREEN, 0, null);
        });
        dialog.show();
        window.setLayout(MATCH_PARENT, MATCH_PARENT);
        window.getInsetsController().hide(WindowInsets.Type.systemBars());
        event(FULLSCREEN, 1, null);
    }

    void destroy() {
        destroyed = true;
        close();
        if (dialog != null) dialog.dismiss();
        if (surface != null) surface.release();
        surface = null;
    }

    @Override public void onSurfaceTextureAvailable(SurfaceTexture image, int width, int height) {
        if (destroyed) return;
        surface = new Surface(image);
        if (player != null) player.setSurface(surface);
        fit();
    }

    @Override public boolean onSurfaceTextureDestroyed(SurfaceTexture image) {
        if (player != null) player.setSurface(null);
        if (surface != null) surface.release();
        surface = null;
        return true;
    }

    @Override public void onSurfaceTextureSizeChanged(SurfaceTexture image, int w, int h) { fit(); }
    @Override public void onSurfaceTextureUpdated(SurfaceTexture image) {}

    @Override public void start() { if (ready) event(PLAY, 0, null); }
    @Override public void pause() { if (ready) event(PAUSE, 0, null); }
    @Override public int getDuration() { return ready ? Math.max(0, player.getDuration()) : 0; }
    @Override public int getCurrentPosition() { return ready ? Math.max(0, player.getCurrentPosition()) : 0; }
    @Override public void seekTo(int ms) { if (ready) player.seekTo(ms, MediaPlayer.SEEK_CLOSEST); }
    @Override public boolean isPlaying() { return ready && player.isPlaying(); }
    @Override public int getBufferPercentage() { return ready ? 100 : 0; }
    @Override public boolean canPause() { return ready; }
    @Override public boolean canSeekBackward() { return getDuration() > 0; }
    @Override public boolean canSeekForward() { return getDuration() > 0; }
    @Override public int getAudioSessionId() { return player == null ? 0 : player.getAudioSessionId(); }
}

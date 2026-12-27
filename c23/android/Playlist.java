package dev.exact.c23;

import android.app.Activity;
import android.content.Intent;
import android.content.res.AssetFileDescriptor;
import android.media.MediaPlayer;
import android.net.Uri;
import android.provider.OpenableColumns;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import java.io.Closeable;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.util.HashSet;
import java.util.LinkedHashMap;
import java.util.Locale;
import java.util.concurrent.ThreadLocalRandom;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;
import static dev.exact.c23.Native.decode;

/** The app model receives opaque track keys. Only Android keeps the
 * provider handles obtained from the system document picker. */
final class Playlist {
    static final int OPEN = 4305;
    static final long LIMIT = 64L * 1024 * 1024;
    interface Resolver { Track open(Main main, Uri uri) throws IOException; }

    abstract static class Track implements Closeable {
        final String name, format;
        final long length;
        Track(String name, String format, long length) {
            this.name = name;
            this.format = format;
            this.length = length;
        }
        abstract void attach(MediaPlayer player) throws IOException;
    }

    static Track read(Main main, Uri uri) throws IOException {
        var resolver = main.getContentResolver();
        String filename = "";
        try (var cursor = resolver.query(uri, new String[]{OpenableColumns.DISPLAY_NAME}, null,null,null)) {
            if (cursor != null && cursor.moveToFirst() && !cursor.isNull(0)) filename = cursor.getString(0);
        }
        String lower = filename.toLowerCase(Locale.ROOT);
        String type = resolver.getType(uri);
        String format;
        if (lower.endsWith(".mp3") || "audio/mpeg".equals(type)) format = "MP3";
        else if (lower.endsWith(".wav") || "audio/wav".equals(type) || "audio/x-wav".equals(type)) format = "WAV";
        else if (lower.endsWith(".mp4") || "video/mp4".equals(type)) format = "MP4";
        else throw new IOException("Unsupported media type");
        AssetFileDescriptor file = resolver.openAssetFileDescriptor(uri,"r");
        if (file == null) throw new IOException("No file descriptor");
        return new Track(filename,format,file.getLength()) {
            @Override void attach(MediaPlayer player) throws IOException {
                player.setDataSource(file.getFileDescriptor(),file.getStartOffset(),length);
            }
            @Override public void close() throws IOException { file.close(); }
        };
    }

    private static boolean plain(String name) {
        return name != null && !name.isEmpty() && name.getBytes(StandardCharsets.UTF_8).length <= 255
                && !name.startsWith("#") && !name.equals(".") && !name.equals("..")
                && name.equals(name.trim()) && !name.matches("(?s).*[:/\\\\\\p{Cntrl}].*");
    }

    private static final class Handles extends LinkedHashMap<String,Track> {
        void release() {
            for (Track track : values()) {
                try { track.close(); } catch (IOException ignored) {}
            }
            clear();
        }

        byte[] json() throws JSONException {
            boolean export = true;
            HashSet<String> seen = new HashSet<>();
            for (Track track : values())
                if (!plain(track.name) || !seen.add(track.name.toLowerCase(Locale.ROOT))) export = false;
            JSONArray list = new JSONArray();
            for (var entry : entrySet()) {
                Track track = entry.getValue();
                String title = plain(track.name) ? track.name : "Track " + (list.length()+1);
                int suffix = title.lastIndexOf('.');
                if (suffix > 0) title = title.substring(0,suffix);
                list.put(new JSONObject().put("id",entry.getKey()).put("title",title)
                        .put("format",track.format).put("name",export ? track.name : ""));
            }
            return new JSONObject().put("tracks",list).put("seed",ThreadLocalRandom.current().nextInt(1,Integer.MAX_VALUE))
                    .toString().getBytes(StandardCharsets.UTF_8);
        }
    }

    private final Main main;
    private final View[] views;
    private final Forma style;
    private Handles current;
    private boolean picking, destroyed, retained;
    private Thread loading;

    Playlist(Main main, View[] views, Forma style) {
        this.main = main;
        this.views = views;
        this.style = style;
        Object previous = main.getLastNonConfigurationInstance();
        current = previous instanceof Handles ? (Handles)previous : new Handles();
    }

    Object retain() {
        retained = true;
        return current;
    }

    void destroy() {
        destroyed = true;
        if (loading != null) loading.interrupt();
        if (!retained) current.release();
    }

    void attach(String id, MediaPlayer player) throws IOException {
        Track track = current.get(id);
        if (track == null) throw new IOException("Unknown track");
        track.attach(player);
    }

    @SuppressWarnings("deprecation")
    boolean effect(String kind, JSONObject args) {
        if (kind.equals("openPlaylist")) {
            if (picking || loading != null) return true;
            picking = true;
            Intent pick = new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
                    .setType("*/*").putExtra(Intent.EXTRA_ALLOW_MULTIPLE,true)
                    .putExtra(Intent.EXTRA_LOCAL_ONLY,true)
                    .putExtra(Intent.EXTRA_MIME_TYPES,new String[]{"audio/wav","audio/x-wav","audio/mpeg","video/mp4"});
            try { main.startActivityForResult(pick,OPEN); }
            catch (android.content.ActivityNotFoundException | SecurityException unavailable) {
                views[0].post(() -> finish(new Handles(),null));
            }
            return true;
        }
        if (kind.equals("fastSeek")) {
            for (int i=0; i<views.length; i++)
                if (views[i] instanceof Player && Native.visible(i)!=0
                        && args.optString("id").equals(decode(Native.domId(i))))
                    ((Player)views[i]).seekTo((int)Math.min(Integer.MAX_VALUE,
                            Math.max(0,1000 * args.optDouble("seconds",0))));
            return true;
        }
        if (kind.equals("scrollIntoView") && args.optString("id").equals("tracks")) {
            for (View view : views) if (view instanceof Lists)
                ((Lists)view).scrollIntoView(args.optString("key"),args.optString("block"),0);
            return true;
        }
        return false;
    }

    private void finish(Handles next, byte[] json) {
        loading = null;
        picking = false;
        if (destroyed || json == null) next.release();
        if (destroyed) return;
        Handles prior = current;
        current = next;
        if (Native.openDocument(json) != 0) main.refreshRows();
        prior.release();
    }

    void result(int requestCode, int resultCode, Intent data) {
        if (requestCode != OPEN || destroyed || loading != null) return;
        Handles next = new Handles();
        var selected = data == null ? null : data.getClipData();
        int count = selected == null ? 1 : selected.getItemCount();
        if (resultCode != Activity.RESULT_OK || data == null || count<1 || count>32) {
            finish(next,null);
            return;
        }
        loading = new Thread(() -> {
            try {
                for (int i=0; i<count; i++) {
                    if (Thread.currentThread().isInterrupted()) throw new IOException("Cancelled");
                    Uri uri = selected == null ? data.getData() : selected.getItemAt(i).getUri();
                    if (uri == null || !"content".equals(uri.getScheme())) throw new IOException("No provider");
                    Track opened = main.tracks.open(main,uri);
                    next.put("track-" + (i+1),opened);
                    if (opened.length<=0 || opened.length>LIMIT) throw new IOException("Invalid size");
                }
                byte[] json = next.json();
                main.runOnUiThread(() -> finish(next,json));
            } catch (IOException | JSONException | IllegalArgumentException | SecurityException failure) {
                main.runOnUiThread(() -> finish(next,null));
            }
        }, "Exact media picker");
        loading.start();
    }

    void prepare(int node, View view) {
        if (view instanceof Button && "none".equals(style.prop(node,"appearance"))) {
            Button button = (Button)view;
            button.setAllCaps(false);
            button.setGravity(Gravity.CENTER);
            button.setPadding(0,0,0,0);
            button.setMinWidth(0);
            button.setMinHeight(0);
        }
    }

    void layout(int i, View view) {
        if (style.has(i,"flex") && style.has(i,"min-height")
                && view.getLayoutParams() instanceof LinearLayout.LayoutParams) {
            var lp = (LinearLayout.LayoutParams)view.getLayoutParams();
            float weight = Forma.number(style.prop(i,"flex"));
            int height = weight>0 ? 0 : Math.round(Forma.number(style.prop(i,"min-height"))
                    * view.getResources().getDisplayMetrics().density);
            if (lp.weight!=weight || lp.height!=height) {
                lp.weight=weight;
                lp.height=height;
                view.setLayoutParams(lp);
            }
        }
    }

    static void focus(View[] views) {
        String id = decode(Native.takeFocusId());
        if (id.isEmpty()) return;
        for (int i=0; i<views.length; i++) {
            if (views[i] != null && Native.visible(i)!=0
                    && (id.equals(decode(Native.domId(i))) || id.equals(decode(Native.id(i))))) {
                views[i].setFocusableInTouchMode(true);
                views[i].requestFocus();
                return;
            }
        }
        for (View view : views) if (view instanceof Lists) ((Lists)view).focusTrack(id);
    }

    boolean shortcut(KeyEvent event) {
        return shortcut(main,views,style,event,false);
    }

    static boolean shortcut(Main main,View[] views,Forma style,KeyEvent event,boolean files) {
        if (event.getAction()!=KeyEvent.ACTION_DOWN) return false;
        int code=event.getKeyCode();
        if (files && main.getCurrentFocus() instanceof android.widget.EditText
                && code!=KeyEvent.KEYCODE_ESCAPE && code!=KeyEvent.KEYCODE_F3 && code!=KeyEvent.KEYCODE_F5
                && !event.isCtrlPressed()) return false;
        String key;
        switch (code) {
            case KeyEvent.KEYCODE_MOVE_HOME: key="Home"; break;
            case KeyEvent.KEYCODE_MOVE_END: key="End"; break;
            case KeyEvent.KEYCODE_DPAD_LEFT: key="ArrowLeft"; break;
            case KeyEvent.KEYCODE_DPAD_RIGHT: key="ArrowRight"; break;
            case KeyEvent.KEYCODE_DPAD_UP: key="ArrowUp"; break;
            case KeyEvent.KEYCODE_DPAD_DOWN: key="ArrowDown"; break;
            case KeyEvent.KEYCODE_ESCAPE: key="Escape"; break;
            case KeyEvent.KEYCODE_F3: key="F3"; break;
            case KeyEvent.KEYCODE_F5: key="F5"; break;
            case KeyEvent.KEYCODE_SPACE: key=files?" ":"Space"; break;
            case KeyEvent.KEYCODE_PAGE_UP: key="PageUp"; break;
            case KeyEvent.KEYCODE_PAGE_DOWN: key="PageDown"; break;
            case KeyEvent.KEYCODE_ENTER: case KeyEvent.KEYCODE_NUMPAD_ENTER: key="Enter"; break;
            case KeyEvent.KEYCODE_DEL: key="Backspace"; break;
            case KeyEvent.KEYCODE_MEDIA_PLAY: key="MediaPlay"; break;
            case KeyEvent.KEYCODE_MEDIA_PAUSE: key="MediaPause"; break;
            case KeyEvent.KEYCODE_MEDIA_PLAY_PAUSE: key="MediaPlayPause"; break;
            case KeyEvent.KEYCODE_MEDIA_NEXT: key="MediaTrackNext"; break;
            case KeyEvent.KEYCODE_MEDIA_PREVIOUS: key="MediaTrackPrevious"; break;
            default:
                if (code>=KeyEvent.KEYCODE_0 && code<=KeyEvent.KEYCODE_9)
                    key=Character.toString((char)('0'+code-KeyEvent.KEYCODE_0));
                else if (event.isCtrlPressed() && code>=KeyEvent.KEYCODE_A && code<=KeyEvent.KEYCODE_Z)
                    key=Character.toString((char)('a'+code-KeyEvent.KEYCODE_A));
                else return false;
        }
        int mask=(event.isShiftPressed()?1:0)|(event.isCtrlPressed()?2:0)|(event.isAltPressed()?4:0)
                |(event.isMetaPressed()?8:0)|(event.getRepeatCount()>0?16:0);
        boolean sent=false;
        for (View view : views)
            if (view instanceof Lists && ((Lists)view).keyOnTrack(main.getCurrentFocus(),key,mask)) sent=true;
        if (!sent) sent=Native.shortcut(0,key,mask)!=0;
        if (sent && (Native.prevented() || key.equals("MediaPlay") || key.equals("MediaPause"))) {
            main.refreshRows();
            return true;
        }
        if ((mask&28)!=0) return false;
        String shortcut=((mask&2)!=0?"Control+":"")+((mask&1)!=0?"Shift+":"")
                +(key.length()==1?key.toUpperCase(Locale.ROOT):key);
        for (int i=0; i<views.length; i++) {
            if (views[i]==null || Native.visible(i)==0 || Native.disabled(i)!=0) continue;
            for (String binding : style.prop(i,"aria-keyshortcuts").split(" "))
                if (binding.equals(shortcut) && views[i].performClick()) return true;
        }
        return false;
    }
}

package android.content;

import android.net.Uri;
import android.os.Parcelable;
import java.util.ArrayList;
import java.util.HashMap;

public class Intent {
    public String action;
    public Intent setAction(String value) { action = value; return this; }
    public String type;
    public int flags;
    public ClipData clip;
    public final HashMap<String, Object> extras = new HashMap<>();

    public Intent(String action) { this.action = action; }
    public Intent(String action, Uri data) { this(action); }
    public Intent setType(String value) { type = value; return this; }
    public Intent addFlags(int bits) { flags |= bits; return this; }
    public void setClipData(ClipData value) { clip = value; }
    public Intent putExtra(String key, String value) { extras.put(key, value); return this; }
    public Intent putExtra(String key, Parcelable value) { extras.put(key, value); return this; }
    public Intent putParcelableArrayListExtra(String key, ArrayList<?> value) { extras.put(key, value); return this; }
    public static Intent createChooser(Intent send, CharSequence title) { return send; }
}

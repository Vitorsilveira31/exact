package android.content;

public class ClipboardManager {
    public String copied;
    public void setPrimaryClip(ClipData clip) { copied = clip.text; }
}

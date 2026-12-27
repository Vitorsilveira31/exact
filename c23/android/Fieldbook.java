package dev.exact.c23;

import android.content.Context;
import android.os.Handler;
import android.os.Looper;
import android.text.method.ScrollingMovementMethod;
import android.util.AtomicFile;
import android.view.KeyEvent;
import android.view.View;
import android.widget.EditText;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.TextView;
import android.widget.Toast;
import java.io.File;
import static dev.exact.c23.Native.decode;

/** Keep the Contract's three columns at desktop widths. A narrow window
 * pans across them without dropping folders, actions or editor controls. */
final class Fieldbook extends HorizontalScrollView {
    private static Library library;
    private final Forma style;
    final LinearLayout content;
    private boolean hasEditor;
    private boolean showEditor;
    private String preview;

    static File path(Context context) {
        return new File(context.getNoBackupFilesDir(),"fieldbook-v1.json");
    }

    private static final class Library extends Store.Persistence {
        private final Context app;
        private final Handler ui=new Handler(Looper.getMainLooper());

        Library(Context app) {
            super(new AtomicFile(path(app)));
            this.app=app;
        }

        @Override int limit() { return 1024*1024; }
        @Override int revision() { return Native.bookVersion(); }
        @Override byte[] snapshot() { return Native.bookData(); }
        @Override boolean load(byte[] data) { return !Native.bookDirty() && Native.bookRestore(data); }
        @Override void failure(boolean reading) {
            String reason=reading ? "Could not load the local library. Saving is disabled to protect your notes."
                    : "Could not write the local library. Changes are still in memory.";
            ui.post(() -> Toast.makeText(app,reason,Toast.LENGTH_LONG).show());
        }
    }

    Fieldbook(Context c, Forma style) {
        super(c);
        this.style=style;
        if (library==null) {
            library=new Library(c.getApplicationContext());
            library.restore();
        }
        content=new LinearLayout(c);
        content.setOrientation(LinearLayout.HORIZONTAL);
        addView(content,LayoutParams.WRAP_CONTENT,LayoutParams.MATCH_PARENT);
    }

    private int dp(int n) {return Math.round(n*getResources().getDisplayMetrics().density);}

    @Override protected void measureChildWithMargins(View child,int w,int used,int h,int usedHeight) {
        int viewport=MeasureSpec.getSize(w)-used;
        int available=MeasureSpec.getSize(h)-usedHeight;
        int width=0;
        for (int i=0;i<content.getChildCount();i++) {
            View pane=content.getChildAt(i);
            int specified=pane.getLayoutParams().width;
            width+=specified>0 ? specified : Math.max(dp(340),Math.min(viewport,dp(512)));
        }
        child.measure(MeasureSpec.makeMeasureSpec(Math.max(viewport,width),MeasureSpec.EXACTLY),
                MeasureSpec.makeMeasureSpec(Math.max(0,available),MeasureSpec.EXACTLY));
    }

    @Override protected void onLayout(boolean changed,int l,int t,int r,int b) {
        super.onLayout(changed,l,t,r,b);
        if (showEditor && getWidth()>0) {
            scrollTo(content.getWidth()-getWidth(),0);
            showEditor=false;
        }
    }

    View create(int i) {
        if (i==0) return this;
        if ("scroll".equals(decode(Native.tag(i)))) {
            // The list itself owns vertical scrolling and row virtualization.
            LinearLayout panel=new LinearLayout(getContext());
            panel.setOrientation(LinearLayout.VERTICAL);
            return panel;
        }
        if ("markdown-preview".equals(decode(Native.id(i)))) {
            TextView text=new TextView(getContext());
            text.setHint(decode(Native.placeholder(i)));
            text.setTextIsSelectable(true);
            text.setMovementMethod(ScrollingMovementMethod.getInstance());
            text.setVerticalScrollBarEnabled(true);
            return text;
        }
        return null;
    }

    void format(TextView text,String source) {
        if (!source.equals(preview)) {
            LocalChat.format(text,source);
            preview=source;
        }
    }

    void limit(EditText field) {
        field.setFilters(new android.text.InputFilter[]{(src,start,end,dest,dstart,dend) -> {
            if (start==end) return null;
            int length=dest.length()-(dend-dstart)+(end-start);
            if (length<=16384/3) return null;
            if (length<=16384) {
                String next=dest.subSequence(0,dstart).toString()+src.subSequence(start,end)
                        +dest.subSequence(dend,dest.length());
                if (next.getBytes(java.nio.charset.StandardCharsets.UTF_8).length<=16384) return null;
            }
            Toast.makeText(getContext(),"Field limit is 16 KiB of UTF-8 text.",Toast.LENGTH_SHORT).show();
            return dest.subSequence(dstart,dend);
        }});
    }

    void update(int i,View v) {
        if (Native.parent(i)==0 && Native.width(i)>0 && v.getLayoutParams() instanceof LinearLayout.LayoutParams) {
            int width=dp(Native.width(i));
            if (width!=v.getLayoutParams().width) {
                v.getLayoutParams().width=width;
                requestLayout();
            }
        }
        if (v instanceof EditText && style.has(i,"readonly")) {
            boolean locked="true".equals(style.prop(i,"readonly")) || Native.disabled(i)!=0;
            v.setFocusable(!locked);
            v.setFocusableInTouchMode(!locked);
            ((EditText)v).setCursorVisible(!locked);
        }
        if ("new-window".equals(v.getTag())) {
            // The native library holds one document per process.
            v.setEnabled(false);
            v.setAlpha(.5f);
            v.setOnClickListener(null);
            v.setClickable(false);
        }
        if ("status".equals(decode(Native.role(i)))) v.setAccessibilityLiveRegion(ACCESSIBILITY_LIVE_REGION_POLITE);
    }

    void sync() {
        library.persist();
        boolean editor=findViewWithTag("editor-title")!=null;
        if (editor && !hasEditor) showEditor=true;
        hasEditor=editor;
    }

    boolean shortcut(KeyEvent event) {
        if (event.getAction()!=KeyEvent.ACTION_DOWN || event.getRepeatCount()!=0 || event.isAltPressed()
                || !event.isMetaPressed() && !event.isCtrlPressed() || Native.dialog()>=0) return false;
        String target;
        if (event.isShiftPressed()) switch (event.getKeyCode()) {
            case KeyEvent.KEYCODE_R: target="timer-reset"; break;
            case KeyEvent.KEYCODE_I: target="pin-btn"; break;
            case KeyEvent.KEYCODE_E: target="archive-btn"; break;
            case KeyEvent.KEYCODE_P: target="preview-btn"; break;
            default: return false;
        } else switch (event.getKeyCode()) {
            case KeyEvent.KEYCODE_N: target="new-note-btn"; break;
            case KeyEvent.KEYCODE_S: target="save-note"; break;
            case KeyEvent.KEYCODE_R: target="reload"; break;
            case KeyEvent.KEYCODE_T: target="timer-toggle"; break;
            case KeyEvent.KEYCODE_D: target="duplicate-btn"; break;
            default: return false;
        }
        View view=findViewWithTag(target);
        return view!=null && view.isEnabled() && view.performClick();
    }
}

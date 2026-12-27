package dev.exact.c23;

import android.app.Activity;
import android.content.Intent;
import android.net.Uri;
import android.os.Handler;
import android.os.Looper;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.ImageView;
import android.widget.LinearLayout;
import java.io.IOException;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.Future;
import org.json.JSONException;
import org.json.JSONObject;
import static dev.exact.c23.Native.decode;

final class FileBrowser {
    static final int OPEN=4306;
    private final Main main;
    private final View[] views;
    private final Surfaces surfaces;
    private final Forma style;
    private final Handler ui=new Handler(Looper.getMainLooper());
    private final int[] tokens=new int[3];
    private final Future<?>[] tasks=new Future<?>[3];
    private final Session session;
    private boolean destroyed,retained;
    private int generation;
    DocumentTree.Access provider;

    private static final class Session {
        boolean picking;
        Uri uri;
        final ExecutorService io=Executors.newSingleThreadExecutor();
        // Only the worker accesses the document table and bitmap cache.
        DocumentTree tree;
    }

    FileBrowser(Main main,View[] views,Forma style,Surfaces surfaces) {
        this.main=main;
        this.views=views;
        this.style=style;
        this.surfaces=surfaces;
        provider=DocumentTree.using(main.getApplicationContext().getContentResolver());
        Object previous=main.getLastNonConfigurationInstance();
        session=previous instanceof Session ? (Session)previous : new Session();
    }

    Object retain() {
        retained=true;
        return session;
    }

    void destroy() {
        destroyed=true;
        for (Future<?> task:tasks) if (task!=null) task.cancel(true);
        for (View v:views) if (v instanceof Picture) ((Picture)v).reset();
        if (!retained) session.io.shutdownNow();
    }

    @SuppressWarnings("deprecation")
    private void choose() {
        if (session.picking) return;
        session.picking=true;
        try {
            Intent intent=new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE)
                    .putExtra(Intent.EXTRA_LOCAL_ONLY,true)
                    .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
            main.startActivityForResult(intent,OPEN);
        } catch (android.content.ActivityNotFoundException | SecurityException missing) {
            ui.post(() -> result(OPEN,Activity.RESULT_CANCELED,null));
        }
    }

    void result(int code,int status,Intent result) {
        if (code!=OPEN || destroyed) return;
        session.picking=false;
        session.uri=status==Activity.RESULT_OK && result!=null ? result.getData() : null;
        if (session.uri==null) {
            int token=Native.filesToken(0);
            if (token!=0) finish(0,token,null);
        } else {
            tokens[0]=0;
            sync();
        }
    }

    private void finish(int slot,int token,byte[] data) {
        if (destroyed || token!=Native.filesToken(slot)) return;
        tasks[slot]=null;
        if (slot==0) generation++;
        if (Native.filesReply(slot,token,data)!=0) main.refreshRows();
    }

    private void start(int slot,int token) {
        String json=decode(Native.filesArgs(slot));
        Uri tree=session.uri;
        tasks[slot]=session.io.submit(() -> {
            try {
                if (session.tree==null)
                    session.tree=new DocumentTree(provider,tree);
                byte[] reply=session.tree.respond(slot,new JSONObject(json));
                ui.post(() -> finish(slot,token,reply));
            } catch (IOException | JSONException | RuntimeException unreadable) {
                ui.post(() -> finish(slot,token,null));
            }
        });
    }

    void sync() {
        if (destroyed) return;
        for (int slot=0;slot<tokens.length;slot++) {
            int token=Native.filesToken(slot);
            if (tokens[slot]==token) continue;
            if (tasks[slot]!=null) tasks[slot].cancel(true);
            tasks[slot]=null;
            tokens[slot]=token;
            if (token<=0) continue;
            if (session.uri==null) {
                if (slot==0) choose();
                else {
                    int key=slot;
                    ui.post(() -> finish(key,token,null));
                }
            } else start(slot,token);
        }
    }

    void prepare(int i,View view) {
        if (view instanceof Button && "none".equals(style.prop(i,"appearance"))) {
            Button b=(Button)view;
            b.setAllCaps(false);
            b.setPadding(0,0,0,0);
            b.setMinHeight(0);
            b.setMinWidth(0);
            b.setGravity(Gravity.CENTER);
        }
        if ("#reader".equals(style.prop(i,"href"))) {
            // A local action. File data never becomes a navigation target.
            view.setOnClickListener(v -> {
                if (Native.press(i)!=0) main.refreshRows();
            });
        }
    }

    void update(int i,View v) {
        if (v instanceof Picture) ((Picture)v).update(i);
        if (style.has(i,"flex") && style.has(i,"min-height")
                && v.getLayoutParams() instanceof LinearLayout.LayoutParams
                && Native.parent(i)>=0 && Native.kind(Native.parent(i))!=Native.ROW) {
            var lp=(LinearLayout.LayoutParams)v.getLayoutParams();
            float weight=Forma.number(style.prop(i,"flex"));
            int height=weight>0 ? 0 : Math.round(Forma.number(style.prop(i,"min-height"))
                    * v.getResources().getDisplayMetrics().density);
            if (weight!=lp.weight || lp.height!=height) {
                lp.weight=weight;
                lp.height=height;
                v.setLayoutParams(lp);
            }
        }
    }

    void menu(int node,View source,String panel) {
        surfaces.show(node,source,panel);
    }

    boolean effect(String kind,JSONObject args) {
        if (!kind.equals("scrollIntoView")) return false;
        String id=args.optString("id");
        for (int i=0; i<views.length; i++) {
            if (views[i] instanceof Lists && Native.visible(i)!=0 && id.equals(decode(Native.domId(i)))) {
                ((Lists)views[i]).scrollIntoView(args.optString("key"),args.optString("block"),args.optInt("offset"));
                break;
            }
        }
        return true;
    }

    final class Picture extends ImageView {
        private Future<?> decodeTask;
        private String current="";
        private int revision=-1;
        Picture() {
            super(main);
            setScaleType(ScaleType.FIT_CENTER);
        }
        void reset() {
            if (decodeTask!=null) decodeTask.cancel(true);
            decodeTask=null;
            if (!current.isEmpty()) setImageDrawable(null);
            current="";
            revision=-1;
        }
        void update(int i) {
            String id=decode(Native.text(i));
            if (generation==revision && current.equals(id)) return;
            reset();
            if (destroyed || id.isEmpty() || session.uri==null) return;
            current=id;
            int version=revision=generation;
            boolean small=decode(Native.id(i)).startsWith("thumb-");
            decodeTask=session.io.submit(() -> {
                try {
                    if (session.tree==null) return;
                    DocumentTree.Photo p=session.tree.photo(id,small);
                    ui.post(() -> {
                        if (!destroyed && current.equals(id) && revision==version) setImageBitmap(p.bitmap);
                    });
                } catch (IOException | RuntimeException invalid) {
                    // Preserve the Contract label for an unavailable thumbnail.
                }
            });
        }
    }
}

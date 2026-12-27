package dev.exact.c23;

import android.content.ContentResolver;
import android.database.Cursor;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.net.Uri;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.util.LruCache;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InterruptedIOException;
import java.io.InputStream;
import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;
import java.util.HashMap;
import java.util.Locale;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

/** Read-only document capabilities for one picker result. Only documents
 * returned by a child query on this tree receive handles. No paths, URIs
 * or document identifiers supplied by the Contract are interpreted. */
final class DocumentTree {
    private static final int TEXT=12288, PICTURE=8*1024*1024;
    private static final String[] COLUMNS={Document.COLUMN_DOCUMENT_ID,Document.COLUMN_DISPLAY_NAME,
            Document.COLUMN_MIME_TYPE,Document.COLUMN_SIZE,Document.COLUMN_LAST_MODIFIED,Document.COLUMN_FLAGS};
    interface Access {
        Cursor query(Uri uri,String[] projection);
        InputStream open(Uri uri) throws IOException;
    }
    static Access using(ContentResolver resolver) {
        return new Access() {
            public Cursor query(Uri uri,String[] columns) { return resolver.query(uri,columns,null,null,null); }
            public InputStream open(Uri uri) throws IOException { return resolver.openInputStream(uri); }
        };
    }
    private final Access resolver;
    private final Uri tree;
    private final HashMap<String,Item> items=new HashMap<>();
    private final HashMap<String,String> ids=new HashMap<>();
    private final LruCache<String,Photo> pictures=new LruCache<String,Photo>(24*1024*1024) {
        @Override protected int sizeOf(String key,Photo value) {return value.bitmap.getAllocationByteCount();}
    };
    private int serial;

    private static final class Item {
        final String id,document,name,up;
        final long size,modified;
        final boolean folder;
        Item(String id,String document,String name,String up,long size,long modified,boolean folder) {
            this.id=id;
            this.document=document;
            this.name=name;
            this.up=up;
            this.size=size;
            this.modified=modified;
            this.folder=folder;
        }
        boolean text() {
            String n=name.toLowerCase(Locale.ROOT);
            return !folder && (n.endsWith(".md") || n.endsWith(".txt"));
        }
        boolean photo() {
            String n=name.toLowerCase(Locale.ROOT);
            return !folder && (n.endsWith(".png") || n.endsWith(".jpg") || n.endsWith(".jpeg")
                    || n.endsWith(".webp") || n.endsWith(".heic") || n.endsWith(".avif"));
        }
    }

    DocumentTree(Access resolver,Uri tree) throws IOException {
        if (tree==null || !"content".equals(tree.getScheme()) || !DocumentsContract.isTreeUri(tree))
            throw new IOException("A directory tree is required");
        this.tree=tree;
        this.resolver=resolver;
        String root=DocumentsContract.getTreeDocumentId(tree);
        String name="Home";
        try (Cursor info=resolver.query(DocumentsContract.buildDocumentUriUsingTree(tree,root),
                new String[]{Document.COLUMN_DISPLAY_NAME})) {
            if (info!=null && info.moveToFirst() && valid(info.getString(0))) name=info.getString(0);
        }
        items.put("",new Item("",root,name,"",0,0,true));
        ids.put(root,"");
    }

    static final class Photo {
        final int width,height;
        final Bitmap bitmap;
        Photo(int width,int height,Bitmap bitmap) {
            this.width=width;
            this.height=height;
            this.bitmap=bitmap;
        }
    }

    private static boolean valid(String name) {
        return name!=null && !name.isEmpty() && !name.equals(".") && !name.equals("..")
                && name.getBytes(StandardCharsets.UTF_8).length<=255 && !name.matches("(?s).*[/\\\\\\p{Cntrl}].*");
    }

    private Item lookup(String id) throws IOException {
        Item item=items.get(id);
        if (item==null) throw new IOException("No such document in the selected tree");
        return item;
    }

    private byte[] read(Item item,int limit) throws IOException {
        if (item.folder || item.size>limit) throw new IOException("Not a supported document");
        Uri document=DocumentsContract.buildDocumentUriUsingTree(tree,item.document);
        try (InputStream input=resolver.open(document)) {
            if (input==null) throw new IOException("Unavailable");
            ByteArrayOutputStream out=new ByteArrayOutputStream();
            byte[] bytes=new byte[8192];
            for (;;) {
                if (Thread.currentThread().isInterrupted()) throw new InterruptedIOException();
                int n=input.read(bytes,0,Math.min(bytes.length,limit-out.size()+1));
                if (n<0) return out.toByteArray();
                if (n==0 || n>limit-out.size()) throw new IOException("Read limit exceeded");
                out.write(bytes,0,n);
            }
        }
    }

    private String text(Item item) throws IOException {
        if (!item.text()) throw new IOException("Not text");
        String content=StandardCharsets.UTF_8.newDecoder().decode(ByteBuffer.wrap(read(item,TEXT))).toString();
        if (content.indexOf('\0')>=0) throw new IOException("Not text");
        return content;
    }

    Photo photo(String id,boolean small) throws IOException {
        Item item=lookup(id);
        if (!item.photo()) throw new IOException("Not a photo");
        String key=id+(small?"/thumbnail":"/preview");
        Photo cached=pictures.get(key);
        if (cached!=null) return cached;
        byte[] data=read(item,PICTURE);
        BitmapFactory.Options o=new BitmapFactory.Options();
        o.inJustDecodeBounds=true;
        BitmapFactory.decodeByteArray(data,0,data.length,o);
        int width=o.outWidth,height=o.outHeight;
        if (width<1 || height<1 || (long)width*height>40_000_000)
            throw new IOException("Invalid image size");
        o.inJustDecodeBounds=false;
        o.inSampleSize=1;
        while (Math.max(width,height)/o.inSampleSize>(small?384:2048)) o.inSampleSize*=2;
        Bitmap bitmap=BitmapFactory.decodeByteArray(data,0,data.length,o);
        if (bitmap==null) throw new IOException("No decoder");
        Photo result=new Photo(width,height,bitmap);
        pictures.put(key,result);
        return result;
    }

    private static int hit(String source,String term,JSONObject row) throws JSONException {
        String[] lines=source.replace("\r\n","\n").replace('\r','\n').split("\n",-1);
        for (int n=0;n<lines.length;n++) {
            String line=lines[n];
            int at=line.toLowerCase(Locale.ROOT).indexOf(term);
            if (at<0) continue;
            int left=Math.max(0,Math.min(at,line.length())-48);
            int right=Math.min(line.length(),left+160);
            if (left<line.length() && Character.isLowSurrogate(line.charAt(left))) left++;
            if (right<line.length() && Character.isLowSurrogate(line.charAt(right))) right--;
            row.put("excerpt",line.substring(left,right).trim());
            return n+1;
        }
        return 0;
    }

    private JSONObject list(Item folder,JSONObject args) throws IOException,JSONException {
        if (!folder.folder) throw new IOException("Not a folder");
        Uri children=DocumentsContract.buildChildDocumentsUriUsingTree(tree,folder.document);
        boolean search=args.optBoolean("inText");
        String term=args.optString("term").trim().toLowerCase(Locale.ROOT);
        int skipped=0;
        JSONArray entries=new JSONArray();
        try (Cursor cursor=resolver.query(children,COLUMNS)) {
            if (cursor==null) throw new IOException("Folder unavailable");
            while (cursor.moveToNext()) {
                if (Thread.currentThread().isInterrupted()) throw new InterruptedIOException();
                if (entries.length()>=1024 || cursor.getPosition()>=1024) break;
                String doc=cursor.getString(0),name=cursor.getString(1);
                int flags=cursor.getInt(5);
                if (doc==null || doc.isEmpty() || !valid(name) || (flags &
                        (Document.FLAG_VIRTUAL_DOCUMENT|Document.FLAG_PARTIAL))!=0) { skipped++; continue; }
                String key=ids.get(doc);
                if (key!=null && (key.isEmpty() || !folder.id.equals(lookup(key).up))) {skipped++;continue;}
                if (key==null) {
                    if (items.size()>=16384) throw new IOException("Too many document handles");
                    key="f"+(++serial);
                    ids.put(doc,key);
                }
                Item item=new Item(key,doc,name,folder.id,Math.max(0,cursor.getLong(3)),
                        Math.max(0,cursor.getLong(4)),Document.MIME_TYPE_DIR.equals(cursor.getString(2)));
                items.put(key,item);
                pictures.remove(key+"/preview");
                pictures.remove(key+"/thumbnail");
                JSONObject row=new JSONObject().put("id",key).put("name",name).put("folder",item.folder)
                        .put("file",!item.folder).put("size",item.size).put("modified",item.modified)
                        .put("excerpt","").put("line",0);
                if (search) {
                    if (!item.text()) continue;
                    try {
                        int line=hit(text(item),term,row);
                        if (line==0) continue;
                        row.put("line",line);
                    } catch (InterruptedIOException stopped) { throw stopped; }
                    catch (IOException | SecurityException unreadable) { skipped++; continue; }
                }
                entries.put(row);
            }
        }
        return new JSONObject().put("location",folder.name).put("up",folder.up)
                .put("skipped",skipped).put("entries",entries);
    }

    byte[] respond(int slot,JSONObject args) throws IOException,JSONException {
        Item item=lookup(args.getString("id"));
        String body;
        switch (slot) {
            case 0: body=list(item,args).toString(); break;
            case 1: body=JSONObject.quote(text(item)); break;
            case 2:
                Photo p=photo(item.id,false);
                body=new JSONObject().put("source",item.id).put("width",p.width).put("height",p.height).toString();
                break;
            default: throw new IOException("Unexpected operation");
        }
        byte[] encoded=body.getBytes(StandardCharsets.UTF_8);
        if (encoded.length>1048576) throw new IOException("Response too large");
        return encoded;
    }
}

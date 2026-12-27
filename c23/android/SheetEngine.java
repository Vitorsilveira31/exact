package dev.exact.c23;

import android.content.Context;
import android.os.Handler;
import android.os.Looper;
import android.util.Base64;
import android.webkit.RenderProcessGoneDetail;
import android.webkit.WebResourceRequest;
import android.webkit.WebResourceResponse;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.util.function.Consumer;

/** Execute the original Sheet TypeScript functions compiled into the APK.
 * Only the fixed bootstrap and Base64 chunks enter evaluateJavascript.
 * The private page has no JavaScript interface or access to app content. */
final class SheetEngine extends WebViewClient implements Sheet.Engine {
    private static final int BLOCK=32768;
    private static final String BOOT=
            "\n;globalThis.sheetInput='';globalThis.sheetOutput=null;"
            +"globalThis.sheetRun=(slot)=>{try{"
            +"const bytes=Uint8Array.from(atob(sheetInput),c=>c.charCodeAt(0));"
            +"const args=JSON.parse(new TextDecoder().decode(bytes));"
            +"const result=slot===0?{text:exactSheet.stock,csv:false}:"
            +"(slot===1?exactSheet.calculate:exactSheet.sortRows)(...args);"
            +"sheetOutput=new TextEncoder().encode(JSON.stringify(result));"
            +"return sheetOutput.length;"
            +"}catch(e){return -1}finally{sheetInput=''}};true";
    private final Context context;
    private final Handler ui=new Handler(Looper.getMainLooper());
    private WebView web;
    private boolean initialized,failed;
    private Consumer<byte[]> reply;
    private String input;
    private int slot;
    private final Runnable timeout=this::fail;

    SheetEngine(Context context) { this.context=context; }

    @Override public void run(int kind,byte[] args,Consumer<byte[]> done) {
        if (failed) {done.accept(null);return;}
        reply=done;
        slot=kind;
        input=Base64.encodeToString(args,Base64.NO_WRAP);
        ui.postDelayed(timeout,30000);
        if (initialized) send(0);
        else open();
    }

    @SuppressWarnings({"SetJavaScriptEnabled","deprecation"})
    private void open() {
        try {
            web=new WebView(context);
            web.setWebViewClient(this);
            WebSettings s=web.getSettings();
            s.setBlockNetworkLoads(true);
            s.setAllowFileAccess(false);
            s.setAllowContentAccess(false);
            s.setAllowFileAccessFromFileURLs(false);
            s.setAllowUniversalAccessFromFileURLs(false);
            s.setDomStorageEnabled(false);
            s.setGeolocationEnabled(false);
            s.setCacheMode(WebSettings.LOAD_NO_CACHE);
            s.setJavaScriptCanOpenWindowsAutomatically(false);
            s.setJavaScriptEnabled(true);
            web.loadData("<meta http-equiv=\"Content-Security-Policy\" content=\"default-src 'none'; base-uri 'none'\">",
                    "text/html","UTF-8");
        } catch (RuntimeException unavailable) { fail(); }
    }

    @Override public boolean shouldOverrideUrlLoading(WebView v, WebResourceRequest request) {return true;}

    @Override public WebResourceResponse shouldInterceptRequest(WebView v, WebResourceRequest request) {
        return new WebResourceResponse("text/plain","UTF-8",new ByteArrayInputStream(new byte[0]));
    }

    @Override public boolean onRenderProcessGone(WebView v, RenderProcessGoneDetail detail) {
        fail();
        return true;
    }

    @Override public void onPageFinished(WebView page,String url) {
        if (page!=web || initialized || failed) return;
        try (var in=context.getAssets().open("sheet.js")) {
            ByteArrayOutputStream js=new ByteArrayOutputStream();
            byte[] bytes=new byte[8192];
            for (int n;(n=in.read(bytes))!=-1;) js.write(bytes,0,n);
            initialized=true;
            web.evaluateJavascript(js.toString(StandardCharsets.UTF_8.name())+BOOT,value -> {
                if ("true".equals(value)) send(0);
                else fail();
            });
        } catch (IOException | RuntimeException broken) {fail();}
    }

    private void send(int offset) {
        if (web==null || reply==null) return;
        if (offset<input.length()) {
            int next=Math.min(offset+BLOCK,input.length());
            web.evaluateJavascript("sheetInput+='"+input.substring(offset,next)+"';true",value -> {
                if ("true".equals(value)) send(next);
                else fail();
            });
            return;
        }
        input=null;
        web.evaluateJavascript("sheetRun("+slot+")",value -> {
            if (web==null) return;
            try {
                int length=Integer.parseInt(value);
                if (length<1 || length>4194304) { finish(null);return; }
                receive(length,new ByteArrayOutputStream(length));
            } catch (NumberFormatException invalid) {fail();}
        });
    }

    private void receive(int total,ByteArrayOutputStream output) {
        if (web==null) return;
        int from=output.size(), to=Math.min(total,from+BLOCK);
        web.evaluateJavascript("btoa(String.fromCharCode(...sheetOutput.subarray("+from+","+to+")))",value -> {
            if (web==null) return;
            try {
                String s=(String)new org.json.JSONTokener(value).nextValue();
                byte[] bytes=Base64.decode(s,Base64.DEFAULT);
                if (bytes.length!=to-from) {fail();return;}
                output.write(bytes,0,bytes.length);
                if (to==total) finish(output.toByteArray());
                else receive(total,output);
            } catch (RuntimeException | org.json.JSONException invalid) {fail();}
        });
    }

    private void finish(byte[] result) {
        ui.removeCallbacks(timeout);
        Consumer<byte[]> done=reply;
        reply=null;
        input=null;
        if (done!=null) done.accept(result);
    }

    private void fail() {
        failed=true;
        finish(null);
        destroy();
    }

    @Override public void destroy() {
        ui.removeCallbacks(timeout);
        failed=true;
        reply=null;
        input=null;
        if (web!=null) { web.destroy(); web=null; }
    }
}

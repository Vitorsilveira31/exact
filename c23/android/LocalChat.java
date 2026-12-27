package dev.exact.c23;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.graphics.Typeface;
import android.text.SpannableStringBuilder;
import android.text.Spanned;
import android.text.style.RelativeSizeSpan;
import android.text.style.StyleSpan;
import android.text.style.TypefaceSpan;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.View;
import android.widget.Button;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.util.regex.Matcher;
import java.util.regex.Pattern;
import org.json.JSONException;
import org.json.JSONObject;
import static dev.exact.c23.Native.decode;

final class LocalChat {
    static final int SAVE = 4303;
    private final Main main;
    private final Streams.Factory sockets;
    private final View[] views;
    final ChatHistory history;
    private final Forma style;
    private final ChatExchange[] exchanges = new ChatExchange[Native.requestCount()];
    private ScrollView reading;
    private String saving;
    private boolean follow;
    private final Runnable scrollEnd = () -> {
        if (follow && reading != null && reading.getVisibility() == View.VISIBLE)
            reading.scrollTo(0, reading.getChildAt(0).getHeight());
    };

    LocalChat(Main main, Streams.Factory sockets, View[] views, Forma style) {
        this.main = main;
        this.sockets = sockets;
        this.views = views;
        this.style = style;
        this.history = Native.chatHistory() ? new ChatHistory(main, views, style) : null;
    }

    Runnable request(int slot, int token, String method, String url, byte[] body) {
        return exchanges[slot] = new ChatExchange(main, sockets, slot, token, method, url, body);
    }

    void cancel(int slot) {
        ChatExchange job = exchanges[slot];
        exchanges[slot] = null;
        if (job != null) job.cancel();
    }

    void destroy() {
        if (history != null) history.destroy();
        for (int i = 0; i < exchanges.length; i++) cancel(i);
        if (reading != null) reading.removeCallbacks(scrollEnd);
        saving = null;
    }

    void closeRequest() {
        if (history != null) {
            if (!history.key("Escape", 0)) main.finish();
            return;
        }
        if (Native.event(0, 131072, null) == 0) return;
        boolean stay = Native.prevented();
        main.refreshRows();
        if (!stay) main.finish();
    }

    boolean shortcut(KeyEvent key) {
        if (history != null) return history.shortcut(key);
        if (key.getKeyCode() == KeyEvent.KEYCODE_ESCAPE) {
            if (key.getAction() == KeyEvent.ACTION_DOWN && key.getRepeatCount() == 0) {
                Native.event(0, 65536, "Escape".getBytes(StandardCharsets.UTF_8));
                boolean handled = Native.prevented();
                main.refreshRows();
                return handled;
            }
            return true;
        }
        if (key.getKeyCode() != KeyEvent.KEYCODE_H || !key.isCtrlPressed()) return false;
        View history = views[0].findViewWithTag("history");
        if (history == null) return false;
        if (key.getAction() == KeyEvent.ACTION_DOWN && key.getRepeatCount() == 0) history.performClick();
        return true;
    }

    // An export presents Android's document picker. A cancelled picker
    // discards the in-memory snapshot and never opens an output stream.
    @SuppressWarnings("deprecation")
    boolean effect(String kind, JSONObject args) throws JSONException {
        if (history != null && history.effect(kind, args)) return true;
        if (kind.equals("close")) {
            destroy();
            main.finish();
            return true;
        }
        if (!kind.equals("saveFile")) return false;
        String name = args.getString("suggestedName");
        if (saving != null || !name.matches("[A-Za-z0-9 ]+[.](md|json)")) return true;
        Intent intent = new Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
                .setType(name.endsWith(".md") ? "text/markdown" : "application/json")
                .putExtra(Intent.EXTRA_TITLE, name);
        saving = args.getString("text");
        try { main.startActivityForResult(intent, SAVE); }
        catch (android.content.ActivityNotFoundException | SecurityException error) {
            saving = null;
            failedSave();
        }
        return true;
    }

    private void failedSave() {
        if (!main.isDestroyed()) Toast.makeText(main, "Could not save file.", Toast.LENGTH_SHORT).show();
    }

    void result(int requestCode, int resultCode, Intent data) {
        if (history != null) history.result(requestCode, resultCode, data);
        if (requestCode != SAVE) return;
        String text = saving;
        saving = null;
        if (resultCode != Activity.RESULT_OK || text == null || data == null || data.getData() == null
                || !"content".equals(data.getData().getScheme())) return;
        var target = data.getData();
        new Thread(() -> {
            try (var out = main.getContentResolver().openOutputStream(target, "wt")) {
                if (out == null) throw new IOException("Missing destination");
                out.write(text.getBytes(StandardCharsets.UTF_8));
            } catch (IOException | SecurityException | IllegalArgumentException error) {
                main.runOnUiThread(this::failedSave);
            }
        }, "Exact document export").start();
    }

    boolean toolbar(int node) {
        if (Native.kind(node) != Native.ROW) return false;
        int controls = 0;
        for (int j = node+1; j < views.length && Native.parent(j) >= node; j++)
            if (Native.parent(j) == node && Native.kind(j) == Native.BUTTON) controls++;
        return controls > 1;
    }

    /** Keep fixed-width actions reachable when a desktop-sized row
     * exceeds the phone's width. Wider displays have no horizontal scroll. */
    static final class Toolbar extends HorizontalScrollView {
        final LinearLayout content;
        Toolbar(Context context) {
            super(context);
            setFillViewport(true);
            setHorizontalScrollBarEnabled(false);
            content = new LinearLayout(context);
            content.setOrientation(LinearLayout.HORIZONTAL);
            content.setGravity(Gravity.CENTER_VERTICAL);
            addView(content, LayoutParams.WRAP_CONTENT, LayoutParams.MATCH_PARENT);
        }

        @Override protected void measureChildWithMargins(View child, int w, int used, int h, int hUsed) {
            int available = Math.max(0, MeasureSpec.getSize(w) - used - getPaddingLeft() - getPaddingRight());
            int required = 0;
            for (int i=0; i<content.getChildCount(); i++) {
                View item = content.getChildAt(i);
                if (item.getVisibility() == GONE) continue;
                LinearLayout.LayoutParams lp = (LinearLayout.LayoutParams)item.getLayoutParams();
                int width = lp.width;
                if (width < 0 || width == 0 && item instanceof TextView) {
                    item.measure(MeasureSpec.makeMeasureSpec(available, MeasureSpec.AT_MOST),
                            MeasureSpec.makeMeasureSpec(0, MeasureSpec.UNSPECIFIED));
                    width = item.getMeasuredWidth();
                }
                required += Math.max(0, width) + lp.getMarginStart() + lp.getMarginEnd();
            }
            int mode = MeasureSpec.getMode(h);
            child.measure(MeasureSpec.makeMeasureSpec(Math.max(required,available), MeasureSpec.EXACTLY),
                    MeasureSpec.makeMeasureSpec(Math.max(0, MeasureSpec.getSize(h)-hUsed), mode));
        }
    }

    void prepare(int node, View view) {
        if (view instanceof Button && "none".equals(style.prop(node, "appearance"))) {
            Button button = (Button) view;
            button.setAllCaps(false);
            button.setMinWidth(0);
            button.setMinHeight(0);
            button.setGravity(Gravity.CENTER);
            button.setPadding(0,0,0,0);
        }
        if (view instanceof ScrollView && style.has(node,"scrollFollowEnd")) {
            reading = (ScrollView)view;
            follow = true;
            reading.setOnScrollChangeListener((v,x,y,px,py) -> follow = !v.canScrollVertically(1));
            reading.getChildAt(0).addOnLayoutChangeListener((v,l,t,r,b,ol,ot,or,ob) -> {
                if (follow && b != ob) reading.post(scrollEnd);
            });
        }
    }

    void sync() {
        if (reading != null && reading.getVisibility() == View.GONE) follow = true;
    }

    // No HTML evaluation, link dispatch or remote media. These spans are
    // applied to the formatted reply only, leaving copy and save unchanged.
    private static final Pattern INLINE = Pattern.compile(
            "([*][*]|[_][_]|[*]|[_]|`)([^*_`\\n]+?)\\1");

    void format(TextView view, String source) {
        SpannableStringBuilder out = new SpannableStringBuilder();
        boolean fenced = false, first = true;
        for (String line : source.split("\n", -1)) {
            if (line.startsWith("```")) { fenced = !fenced; continue; }
            if (!first) out.append('\n');
            first = false;
            int start = out.length(), flags = Spanned.SPAN_EXCLUSIVE_EXCLUSIVE;
            if (fenced) {
                if (!line.isEmpty()) out.append(line, new TypefaceSpan("monospace"), flags);
                continue;
            }
            int level = 0;
            while (level < 6 && line.startsWith("#",level)) level++;
            if (level > 0 && line.startsWith(" ",level)) line = line.substring(level+1);
            else level = 0;
            if (line.startsWith("- ") || line.startsWith("* ")) line = "• " + line.substring(2);
            Matcher matcher = INLINE.matcher(line);
            int from = 0;
            while (matcher.find()) {
                out.append(line, from, matcher.start());
                String mark = matcher.group(1);
                Object span = mark.equals("`") ? new TypefaceSpan("monospace")
                        : new StyleSpan(mark.length() == 2 ? Typeface.BOLD : Typeface.ITALIC);
                out.append(matcher.group(2), span, flags);
                from = matcher.end();
            }
            out.append(line, from, line.length());
            if (level > 0 && out.length() > start) {
                out.setSpan(new StyleSpan(Typeface.BOLD), start, out.length(), flags);
                out.setSpan(new RelativeSizeSpan(level==1 ? 1.5f : level==2 ? 1.25f : 1.1f), start, out.length(), flags);
            }
        }
        view.setText(out);
    }
}

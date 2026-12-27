package dev.exact.c23;

import android.content.Context;
import android.graphics.drawable.GradientDrawable;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewConfiguration;
import android.view.ViewGroup;
import android.widget.AbsListView;
import android.widget.BaseAdapter;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ListView;
import android.widget.ScrollView;
import android.widget.TextView;
import java.util.HashMap;
import static android.view.ViewGroup.LayoutParams.MATCH_PARENT;
import static android.view.ViewGroup.LayoutParams.WRAP_CONTENT;
import static dev.exact.c23.Native.decode;

// Android measures variable-height transcript rows and recycles off-screen
// views. Retain each eager record even where mounting 100,000 native view
// trees at once would exceed the process's heap.
final class History extends FrameLayout {
    private final int node, list, bubble;
    private final boolean virtual, plain;
    private final Forma forma;
    private final Runnable refresh;
    private final float density;
    private final Rows adapter = new Rows();
    private final ListView viewport;
    private final ScrollView page;
    private final LinearLayout stack;
    private final HashMap<String, String> repeated = new HashMap<>();
    private int count, version = -1;
    private Message[] eager;
    private boolean syncing, priorStart = true, priorEnd = true;
    private int scheduled, seek = -1, offset;
    private boolean alignEnd;
    private String declared = "";

    static int template(int i) {
        if (Native.listEnd(i) != 0 && (Native.eventMask(i) & Native.REACHSTART) != 0) return i;
        if ("scroll".equals(decode(Native.tag(i))) && i + 1 < Native.count()
                && Native.parent(i + 1) == i && Native.listEnd(i + 1) != 0) return i + 1;
        return -1;
    }

    History(Context context, int node, int list, Forma forma, Runnable refresh) {
        super(context);
        this.node = node;
        this.list = list;
        this.forma = forma;
        this.refresh = refresh;
        density = getResources().getDisplayMetrics().density;
        virtual = list == node;
        plain = Native.kind(list + 1) == Native.TEXT;
        bubble = list + (virtual && !plain ? 3 : 1);
        viewport = new ListView(context) {
            @Override public void scrollListBy(int delta) {
                super.scrollListBy(delta);
                moved();
            }
        };
        viewport.setDivider(null);
        viewport.setDividerHeight(0);
        viewport.setCacheColorHint(0);
        viewport.setSelector(android.R.color.transparent);
        viewport.setItemsCanFocus(true);
        viewport.setAdapter(adapter);
        viewport.setOnScrollListener(new AbsListView.OnScrollListener() {
            public void onScrollStateChanged(AbsListView v, int state) { moved(); }
            public void onScroll(AbsListView v, int first, int shown, int total) { moved(); }
        });
        addView(viewport, MATCH_PARENT, MATCH_PARENT);
        page = new ScrollView(context);
        stack = column();
        page.addView(stack, MATCH_PARENT, WRAP_CONTENT);
        page.setVisibility(GONE);
        addView(page, MATCH_PARENT, MATCH_PARENT);
    }

    private int dp(int n) { return Math.round(n * density); }

    private LinearLayout column() {
        LinearLayout box = new LinearLayout(getContext());
        box.setOrientation(LinearLayout.VERTICAL);
        return box;
    }

    void unmount() {
        if (version < 0) return;
        syncing = true;
        removeCallbacks(deliver);
        scheduled = 0;
        count = 0;
        version = -1;
        eager = null;
        seek = -1;
        repeated.clear();
        stack.removeAllViews();
        adapter.notifyDataSetChanged();
        syncing = false;
        declared = "";
        priorStart = priorEnd = true;
    }

    private boolean atEnd() {
        int n = viewport.getChildCount();
        return n == 0 || (viewport.getLastVisiblePosition() == count - 1
                && viewport.getChildAt(n - 1).getBottom() <= viewport.getHeight() + 1);
    }

    private String key(int row) { return decode(Native.listKey(list, row)); }

    private int index(String key) {
        if (key == null || key.isEmpty() || count == 0) return -1;
        if (key.equals(key(count - 1))) return count - 1;
        for (int r = 0; r < count - 1; r++) if (key.equals(key(r))) return r;
        return -1;
    }

    void scrollIntoView(String key, boolean end) {
        int target = index(key);
        if (target < 0) return;
        seek = target;
        offset = 0;
        alignEnd = end;
        requestLayout();
    }

    void mount() {
        int next = Native.listVersion(list), size = Native.listCount(list);
        String y = forma.prop(node, "scrollTop");
        boolean move = !declared.equals(y);
        if (next == version && count == size && !move) return;
        boolean first = version < 0;
        boolean follow = "true".equals(forma.prop(node, "scrollFollowEnd"));
        boolean end = atEnd();
        String anchor = null;
        if (!first && virtual && viewport.getChildCount() != 0) {
            View top = viewport.getChildAt(0);
            anchor = ((Row)top).key;
            offset = top.getTop();
        }
        syncing = true;
        version = next;
        count = size;
        declared = y;
        boolean full = !virtual && count <= 1000;
        stack.removeAllViews();
        viewport.setVisibility(full ? GONE : VISIBLE);
        page.setVisibility(full ? VISIBLE : GONE);
        if (!virtual) {
            repeated.clear();
            eager = new Message[count];
            try {
                for (int r = 0; r < count; r++) {
                    Message message = eager[r] = new Message(r);
                    if (full) {
                        Row row = new Row();
                        row.bind(message, r);
                        stack.addView(row, MATCH_PARENT, WRAP_CONTENT);
                    }
                }
            } finally {
                Native.listBind(list, -1);
            }
        }
        adapter.notifyDataSetChanged();
        if (count != 0 && !full) {
            boolean tail = (move && Forma.number(y) >= 1000000)
                    || (first && "end".equals(forma.prop(node, "scroll-start")))
                    || (!first && follow && end);
            alignEnd = tail;
            seek = tail ? count - 1 : index(anchor);
            if (seek < 0) { seek = 0; offset = 0; }
        }
        requestLayout();
    }

    @Override protected void onMeasure(int w, int h) {
        if (MeasureSpec.getMode(h) == MeasureSpec.UNSPECIFIED)
            h = MeasureSpec.makeMeasureSpec(dp(Math.round(Forma.number(forma.prop(node, "min-height")))),
                    MeasureSpec.EXACTLY);
        super.onMeasure(w, h);
    }

    @Override protected void onLayout(boolean changed, int x, int y, int r, int b) {
        syncing = true;
        if (seek >= 0 && seek < count && viewport.getMeasuredHeight() > 0) {
            int top = offset;
            if (alignEnd) {
                View last = adapter.getView(seek, null, viewport);
                last.measure(MeasureSpec.makeMeasureSpec(viewport.getMeasuredWidth(), MeasureSpec.EXACTLY),
                        MeasureSpec.makeMeasureSpec(0, MeasureSpec.UNSPECIFIED));
                top = viewport.getMeasuredHeight() - last.getMeasuredHeight();
            }
            viewport.setSelectionFromTop(seek, top);
            seek = -1;
        }
        super.onLayout(changed, x, y, r, b);
        priorStart = !viewport.canScrollList(-1);
        priorEnd = !viewport.canScrollList(1);
        syncing = false;
    }

    private void moved() {
        if (syncing || !virtual || count == 0 || viewport.getChildCount() == 0) return;
        boolean start = !viewport.canScrollList(-1);
        boolean end = !viewport.canScrollList(1);
        if (start && !priorStart) scheduled = Native.REACHSTART;
        if (end && !priorEnd) scheduled = Native.REACHEND;
        priorStart = start;
        priorEnd = end;
        if (scheduled != 0 || plain) {
            removeCallbacks(deliver);
            post(deliver);
        }
    }

    private final Runnable deliver = this::commitScroll;
    private void commitScroll() {
        int kind = scheduled;
        scheduled = 0;
        if (Native.visible(list) == 0 || viewport.getChildCount() == 0) return;
        int changed = 0;
        if (plain) {
            int first = viewport.getFirstVisiblePosition();
            double step = Forma.number(forma.prop(node, "estimated-item-height"));
            changed = Native.scroll(list, 0, first * step - viewport.getChildAt(0).getTop() / density);
        }
        if (kind != 0) changed |= Native.event(list, kind, null);
        if (changed != 0) refresh.run();
    }

    private String common(String value) {
        if (virtual || repeated.size() > 128) return value;
        String prior = repeated.putIfAbsent(value, value);
        return prior == null ? value : prior;
    }

    private final class Message {
        final String key, id, text, sender, meta;
        final boolean outgoing;
        Message(int row) {
            if (Native.listBind(list, row) == 0) throw new IllegalStateException("Missing message " + row);
            key = key(row);
            id = decode(Native.id(bubble));
            text = common(decode(Native.text(plain ? bubble : bubble + 3)));
            sender = plain ? "" : common(decode(Native.text(bubble + 1)));
            meta = plain ? "" : decode(Native.text(bubble + 4));
            outgoing = !plain && "flex-end".equals(forma.prop(bubble, "align-items"));
        }
    }

    private final class Rows extends BaseAdapter {
        @Override public int getCount() { return !virtual && count <= 1000 ? 0 : count; }
        @Override public Object getItem(int at) { return key(at); }
        @Override public long getItemId(int at) { return at; }
        @Override public View getView(int at, View existing, ViewGroup parent) {
            Row row = existing instanceof Row ? (Row)existing : new Row();
            if (virtual) {
                try { row.bind(new Message(at), at); }
                finally { Native.listBind(list, -1); }
            } else row.bind(eager[at], at);
            return row;
        }
    }

    private final class Row extends LinearLayout {
        private final LinearLayout message = column(), card = column();
        private final TextView name = label(11), text = label(14), meta = label(10), reply = label(11);
        private final GradientDrawable surface = new GradientDrawable();
        private String key;
        private int row;
        private float downX, downY;
        private boolean swiping;

        private TextView label(int size) {
            TextView label = new TextView(getContext());
            label.setTextSize(TypedValue.COMPLEX_UNIT_DIP, size);
            label.setIncludeFontPadding(false);
            return label;
        }

        Row() {
            super(History.this.getContext());
            setOrientation(VERTICAL);
            if (plain) {
                text.setTextSize(16);
                text.setPadding(dp(12), dp(4), dp(12), dp(4));
                text.setMinHeight(dp(28));
                addView(text, MATCH_PARENT, WRAP_CONTENT);
                return;
            }
            setPadding(dp(12), dp(5), dp(12), dp(5));
            LinearLayout hit = column();
            hit.addView(message, MATCH_PARENT, WRAP_CONTENT);
            addView(hit, MATCH_PARENT, WRAP_CONTENT);
            message.addView(name, WRAP_CONTENT, WRAP_CONTENT);
            name.setTextColor(0xff53637b);
            surface.setCornerRadius(dp(12));
            card.setBackground(surface);
            card.setPadding(dp(10), dp(10), dp(10), dp(10));
            LinearLayout.LayoutParams content = new LinearLayout.LayoutParams(WRAP_CONTENT, WRAP_CONTENT);
            content.topMargin = dp(3);
            message.addView(card, content);
            text.setLineSpacing(0, 1.2f);
            card.addView(text, WRAP_CONTENT, WRAP_CONTENT);
            LinearLayout.LayoutParams info = new LinearLayout.LayoutParams(WRAP_CONTENT, WRAP_CONTENT);
            info.topMargin = dp(5);
            card.addView(meta, info);
            if (virtual) {
                hit.setOnTouchListener(this::swipe);
                hit.setOnLongClickListener(v -> respond(true));
                hit.setOnClickListener(v -> {});
                reply.setTextColor(0xff2668d8);
                reply.setPadding(dp(4), dp(4), dp(4), dp(4));
                reply.setFocusable(true);
                reply.setOnClickListener(v -> respond(false));
                LinearLayout.LayoutParams action = new LinearLayout.LayoutParams(WRAP_CONTENT, WRAP_CONTENT);
                action.gravity = Gravity.END;
                addView(reply, action);
            }
        }

        void bind(Message record, int row) {
            this.row = row;
            key = record.key;
            text.setText(record.text);
            if (plain) {
                text.setTag(record.id);
                return;
            }
            message.setTag(record.id);
            message.setGravity(record.outgoing ? Gravity.END : Gravity.START);
            surface.setColor(record.outgoing ? 0xff2668d8 : 0xffffffff);
            name.setText(record.sender);
            text.setTextColor(record.outgoing ? 0xffffffff : 0xff17283f);
            meta.setText(record.meta);
            meta.setTextColor(record.outgoing ? 0xffdce8ff : 0xff53637b);
            if (virtual) {
                View hit = getChildAt(0);
                hit.setTag(decode(Native.id(list + 2)));
                hit.animate().cancel();
                hit.setTranslationX(0);
                reply.setTag(decode(Native.id(list + 8)));
                reply.setText(decode(Native.text(list + 9)));
            }
        }

        @Override protected void onMeasure(int width, int height) {
            int available = MeasureSpec.getSize(width) - getPaddingLeft() - getPaddingRight();
            if (!plain) text.setMaxWidth(Math.max(1, Math.round(available * .88f) - dp(20)));
            super.onMeasure(width, height);
        }

        private boolean respond(boolean swipe) {
            if (row >= count || !key.equals(key(row)) || Native.listBind(list, row) == 0) return false;
            Native.clock();
            int changed = swipe ? Native.event(list + 2, Native.SWIPE, null) : Native.press(list + 8);
            Native.listBind(list, -1);
            if (changed != 0) refresh.run();
            return changed != 0;
        }

        private boolean swipe(View hit, MotionEvent event) {
            int action = event.getActionMasked();
            if (action == MotionEvent.ACTION_DOWN) {
                downX = event.getX();
                downY = event.getY();
                swiping = false;
            }
            float dx = event.getX() + hit.getTranslationX() - downX;
            if (action == MotionEvent.ACTION_MOVE && !swiping && dx > Math.abs(event.getY() - downY)
                    && dx > ViewConfiguration.get(getContext()).getScaledTouchSlop()) {
                swiping = true;
                hit.cancelLongPress();
                hit.getParent().requestDisallowInterceptTouchEvent(true);
            }
            if (!swiping) return false;
            if (action == MotionEvent.ACTION_MOVE) hit.setTranslationX(Math.min(dp(96), Math.max(0, dx)));
            if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
                boolean fire = action == MotionEvent.ACTION_UP && hit.getTranslationX() >= dp(52);
                swiping = false;
                hit.setPressed(false);
                hit.getParent().requestDisallowInterceptTouchEvent(false);
                hit.animate().translationX(0).setDuration(160).start();
                if (fire) respond(true);
            }
            return true;
        }
    }
}

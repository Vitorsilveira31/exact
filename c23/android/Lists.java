package dev.exact.c23;

import android.content.Context;
import android.util.SparseArray;
import android.util.SparseIntArray;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import static android.view.ViewGroup.LayoutParams.MATCH_PARENT;
import static android.view.ViewGroup.LayoutParams.WRAP_CONTENT;
import static dev.exact.c23.Native.decode;

// ScrollView owns touch tracking, fling and accessibility. The inner view
// spans the whole list. Virtualized lists mount a window of rows, using
// the C prefix offsets for both layout and seeking.
final class Lists extends FrameLayout {
    private final Forma forma;
    private final int node;
    private final Lists outer;
    private final int owner;
    private final boolean horizontal, virtual, canvasRows;
    private final boolean observeEnd;
    private boolean nearEnd;
    private final Runnable arrival = this::reach;
    private final float density;
    private final SparseIntArray nested = new SparseIntArray();
    final FrameLayout port;
    final Rows rows;
    private int count, extent, pending = -1;
    private final boolean conversation = Native.chatHistory();
    private final boolean queue = Native.playlist();
    private final boolean notes = Native.fieldbook();
    private final boolean browse = Native.files() || Native.sheet();
    private final boolean catalog = Native.shop();
    private int queueVersion=-1, focusedNode=-1, focusedRow=-1;
    private View focused;
    private String queuedFocus="";
    private final SparseIntArray extraHeight = new SparseIntArray();
    private int previousWidth;
    private int seekRow = -1;
    private String alignment;
    private int inset;
    private String declared = "";

    Lists(Context context, Forma forma, int node) {
        this(context, forma, node, null, -1);
    }

    private Lists(Context context, Forma forma, int node, Lists outer, int owner) {
        super(context);
        this.node = node;
        this.forma = forma;
        this.outer = outer;
        this.owner = owner;
        density = getResources().getDisplayMetrics().density;
        horizontal = forma.prop(node, "overflow-x").equals("scroll");
        virtual = notes || forma.prop(node, "virtualized").equals("true");
        canvasRows = virtual && !horizontal && forma.simpleColors && Native.kind(node + 1) == Native.TEXT;
        observeEnd = catalog || (Native.eventMask(node) & Native.REACHEND) != 0;
        rows = new Rows(context);
        port = horizontal ? new HorizontalScrollView(context) : new Vertical(context);
        port.setHorizontalScrollBarEnabled(horizontal && !forma.prop(node, "scrollbar-width").equals("none"));
        port.setVerticalScrollBarEnabled(!horizontal && !canvasRows);
        port.addView(rows, horizontal ? WRAP_CONTENT : MATCH_PARENT, horizontal ? MATCH_PARENT : WRAP_CONTENT);
        addView(port, MATCH_PARENT, MATCH_PARENT);
        port.setOnScrollChangeListener((v, x, y, previousX, previousY) -> {
            int offset = horizontal ? x : y;
            if (outer != null) outer.nested.put(owner, offset);
            if (virtual) rows.show(offset, false);
            checkEnd(offset);
        });
        if (outer != null) pending = outer.nested.get(owner, -1);
    }

    // Let an inbox consume vertical gestures until it reaches the boundary.
    private static final class Vertical extends ScrollView {
        private float lastY;
        Vertical(Context context) { super(context); }
        @Override public boolean dispatchTouchEvent(MotionEvent event) {
            int action = event.getActionMasked();
            float y = event.getY();
            if (action == MotionEvent.ACTION_DOWN)
                getParent().requestDisallowInterceptTouchEvent(true);
            if (action == MotionEvent.ACTION_MOVE && !canScrollVertically(y < lastY ? 1 : -1))
                getParent().requestDisallowInterceptTouchEvent(false);
            lastY = y;
            return super.dispatchTouchEvent(event);
        }
    }

    private int dp(int value) { return Math.round(value * density); }

    @Override protected void onMeasure(int widthSpec, int heightSpec) {
        // The page's ScrollView first probes its column without a height
        // limit. Keep a flex list out of the intrinsic height, so the
        // second pass can give it just the space below the header.
        if (!horizontal && outer == null && MeasureSpec.getMode(heightSpec) == MeasureSpec.UNSPECIFIED)
            heightSpec = MeasureSpec.makeMeasureSpec(0, MeasureSpec.EXACTLY);
        super.onMeasure(widthSpec, heightSpec);
    }

    void mount() {
        int n = Native.listCount(node);
        if ((queue || notes || browse || catalog) && queueVersion != Native.listVersion(node)) {
            queueVersion=Native.listVersion(node);
            if (catalog) {
                extraHeight.clear();
                extent = dp(Native.listOffset(node,n));
            }
            rows.clear();
            focused=null;
            requestLayout();
        }
        if (conversation) {
            // Current selection and stars can change without changing count.
            rows.clear();
            extraHeight.clear();
            extent = dp(Native.listOffset(node, n));
            requestLayout();
        }
        if (count != n) {
            nearEnd = false;
            removeCallbacks(arrival);
            if (n == 0) rows.lastStart = -1;
            rows.clear();
            count = n;
            extent = dp(Native.listOffset(node, n));
            requestLayout();
        }
        String value = forma.prop(node, horizontal ? "scrollLeft" : "scrollTop");
        if (!value.equals(declared)) {
            declared = value;
            pending = Math.max(0, Math.round(Forma.number(value) * density));
            requestLayout();
        }
    }

    void unmount() {
        nearEnd = false;
        removeCallbacks(arrival);
        rows.lastStart = -1;
        if (count == 0) return;
        rows.clear();
        count = extent = 0;
        declared = "";
        pending = 0;
        seekRow = -1;
        nested.clear();
    }

    @Override protected void onLayout(boolean changed, int x, int y, int r, int b) {
        super.onLayout(changed, x, y, r, b);
        if (seekRow >= 0 && seekRow < count && span() > 0) {
            int top = offset(seekRow), bottom = offset(seekRow+1);
            int here = port.getScrollY();
            pending = Math.max(0, inset + ("start".equals(alignment) ? top
                    : "end".equals(alignment) ? bottom-span()
                    : Math.min(top, Math.max(here, bottom-span()))));
            seekRow = -1;
        }
        if (pending >= 0 && span() > 0) {
            int offset = Math.min(pending, Math.max(0, extent - span()));
            pending = -1;
            rows.show(offset, false);
            port.scrollTo(horizontal ? offset : 0, horizontal ? 0 : offset);
        }
        checkEnd(horizontal ? port.getScrollX() : port.getScrollY());
        if (!queuedFocus.isEmpty()) {
            View target=rows.findViewWithTag(queuedFocus);
            if (target==null) target=findTrack(rows,queuedFocus);
            if (target!=null) {
                queuedFocus="";
                target.setFocusableInTouchMode(true);
                target.requestFocus();
            }
        }
    }

    private static View findTrack(View view, String key) {
        if (key.equals(view.getTransitionName())) return view;
        if (view instanceof ViewGroup) {
            ViewGroup group=(ViewGroup)view;
            for (int j=0;j<group.getChildCount();j++) {
                View hit=findTrack(group.getChildAt(j),key);
                if (hit!=null) return hit;
            }
        }
        return null;
    }

    void focusTrack(String key) {
        queuedFocus=key;
        requestLayout();
    }

    boolean keyOnTrack(View target,String key,int mask) {
        if (!(queue || browse) || target==null || target!=focused || Native.listBind(node,focusedRow)==0) return false;
        int sent=Native.shortcut(focusedNode,key,mask);
        Native.listBind(node,-1);
        return sent!=0;
    }

    // The last row must intersect the viewport extended by the trailing
    // reach margin. Only an arrival emits the event, never each fling tick.
    private void checkEnd(int scroll) {
        if (!observeEnd || count == 0 || span() <= 0) return;
        String margins = forma.prop(node, "reach-margin").trim();
        String end = margins.substring(margins.lastIndexOf(' ') + 1);
        float extra = end.endsWith("%") ? span() * Forma.number(end.substring(0, end.length() - 1)) / 100
                : density * Forma.number(end);
        boolean inside = offset(count - 1) < scroll + span() + extra;
        if (inside && !nearEnd) post(arrival);
        if (!inside && nearEnd) removeCallbacks(arrival);
        nearEnd = inside;
    }

    private void reach() {
        if (!nearEnd || !isAttachedToWindow() || Native.visible(node) == 0) return;
        Native.clock();
        int change = catalog ? Native.shopMore(node) : Native.event(node, Native.REACHEND, null);
        if (change != 0) ((Main)getContext()).refreshRows();
    }

    private int span() { return horizontal ? port.getWidth() : port.getHeight(); }

    private int offset(int row) {
        int offset = dp(Native.listOffset(node, row));
        for (int i=0; i<extraHeight.size() && extraHeight.keyAt(i)<row; i++)
            offset += extraHeight.valueAt(i);
        return offset;
    }

    void scrollIntoView(String key, String block, int adjustment) {
        for (int i = 0; i < count; i++) {
            if (!key.equals(decode(Native.listKey(node, i)))) continue;
            seekRow = i;
            alignment = block;
            inset = dp(adjustment);
            requestLayout();
            return;
        }
    }

    void scrollIntoView(String key) {
        for (int row = 0; row < count; row++) {
            if (!key.equals(decode(Native.listKey(node, row)))) continue;
            int here = horizontal ? port.getScrollX() : port.getScrollY();
            pending = Math.min(offset(row), Math.max(here, offset(row + 1) - span()));
            requestLayout();
            return;
        }
    }

    private int containing(int coordinate) {
        int first = 0, last = count;
        while (first < last) {
            int mid = first + (last - first) / 2;
            if (offset(mid + 1) <= coordinate) first = mid + 1;
            else last = mid;
        }
        return first;
    }

    private boolean activate() {
        return outer == null || outer.activate() && Native.listBind(outer.node, owner) != 0;
    }

    private void deactivate() {
        Native.listBind(node, -1);
        if (outer != null) outer.deactivate();
    }

    private void decorate(int i, View view) {
        String tag = decode(Native.id(i));
        if (!tag.isEmpty()) view.setTag(tag);
        int side = dp(Native.paddingX(i));
        // A plain vertical list provides list-row-inset for unauthored
        // sides. Forma applies each explicit edge after these defaults.
        if (canvasRows && i == node + 1 && side == 0 && !forma.has(i, "padding")
                && !forma.has(node, "listStyle")) side = dp(16);
        view.setPadding(side, dp(Native.paddingTop(i)), side, dp(Native.padding(i)));
        forma.apply(i, view);
    }

    private void text(int i, TextView label) {
        label.setText(decode(Native.text(i)));
        if (forma.simpleColors && Native.kind(i) == Native.TEXT) label.setIncludeFontPadding(false);
        if (Native.fontSize(i) > 0)
            label.setTextSize(TypedValue.COMPLEX_UNIT_DIP, Native.fontSize(i));
    }

    private void pressable(View view, int i, int row) {
        if (Native.pressable(i) == 0 || Native.disabled(i) != 0) return;
        view.setFocusable(true);
        if (browse) {
            int[] modifiers={0};
            view.setTransitionName(decode(Native.domId(i)));
            view.setOnFocusChangeListener((v,on) -> {
                if (on) { focused=v; focusedNode=i; focusedRow=row; }
                else if (focused==v) focused=null;
            });
            view.setOnTouchListener((v,event) -> {
                if (event.getActionMasked()==MotionEvent.ACTION_DOWN) {
                    int m=event.getMetaState();
                    modifiers[0]=((m&android.view.KeyEvent.META_SHIFT_ON)!=0?1:0)
                            |((m&android.view.KeyEvent.META_CTRL_ON)!=0?2:0)
                            |((m&android.view.KeyEvent.META_ALT_ON)!=0?4:0)
                            |((m&android.view.KeyEvent.META_META_ON)!=0?8:0);
                }
                return false;
            });
            view.setOnClickListener(v -> {
                if (Native.listBind(node,row)==0) return;
                int fired=Native.mousePress(i,modifiers[0]);
                modifiers[0]=0;
                deactivate();
                if (fired!=0) ((Main)getContext()).refreshRows();
            });
            String panel=Native.files() ? forma.prop(i,"contextPopover") : "";
            if (!panel.isEmpty()) {
                view.setOnLongClickListener(v -> {
                    if (Native.listBind(node,row)==0) return false;
                    int fired=Native.event(i,Native.CONTEXTMENU,null);
                    deactivate();
                    if (fired==0) return false;
                    Main main=(Main)getContext();
                    main.files.menu(node,v,panel);
                    main.refreshRows();
                    return true;
                });
                view.setOnContextClickListener(View::performLongClick);
            }
            return;
        }
        view.setOnClickListener(v -> {
            if (!activate() || Native.listBind(node, row) == 0) return;
            Native.clock();
            int fired = Native.press(i);
            deactivate();
            if (fired != 0) ((Main)getContext()).refreshRows();
        });
    }

    private void children(LinearLayout box, int parent, int end) {
        boolean across = box.getOrientation() == LinearLayout.HORIZONTAL;
        for (int i = parent + 1; i < end; i++) {
            if (Native.parent(i) != parent || Native.visible(i) == 0) continue;
            View child;
            if (Native.kind(i) == Native.TEXT) {
                TextView text = new TextView(getContext());
                text(i, text);
                child = text;
            } else {
                LinearLayout group = new LinearLayout(getContext());
                group.setOrientation(Native.kind(i) == Native.ROW ? LinearLayout.HORIZONTAL : LinearLayout.VERTICAL);
                children(group, i, end);
                child = group;
            }
            decorate(i, child);
            int w = Native.width(i) > 0 ? dp(Native.width(i)) : across ? WRAP_CONTENT : MATCH_PARENT;
            int h = Native.height(i) > 0 ? dp(Native.height(i)) : Native.fullHeight(i) != 0 ? MATCH_PARENT : WRAP_CONTENT;
            int grow = across ? Native.flex(i) : 0;
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(grow > 0 ? 0 : w, h, grow);
            if (box.getChildCount() != 0) {
                if (across) lp.setMarginStart(dp(Native.gap(parent)));
                else lp.topMargin = dp(Native.gap(parent));
            }
            box.addView(child, lp);
        }
    }

    private View scroll(int i, int end, int row) {
        boolean across = "scroll".equals(forma.prop(i, "overflow-x"));
        FrameLayout scroller = across ? new HorizontalScrollView(getContext()) : new Vertical(getContext());
        LinearLayout body = new LinearLayout(getContext());
        body.setOrientation(LinearLayout.VERTICAL);
        children(body, i, end);
        scroller.addView(body, across ? WRAP_CONTENT : MATCH_PARENT, across ? MATCH_PARENT : WRAP_CONTENT);
        int position = nested.get(row, 0);
        if (position != 0) scroller.post(() -> scroller.scrollTo(across ? position : 0, across ? 0 : position));
        scroller.setOnScrollChangeListener((v, x, y, oldX, oldY) -> nested.put(row, across ? x : y));
        return scroller;
    }

    private View message(int i, int end, int row) {
        int kind = Native.kind(i);
        boolean plain = kind == Native.TEXT || kind == Native.BUTTON && Native.richButton(i) == 0;
        View view;
        if (catalog && "image".equals(decode(Native.tag(i)))) {
            view = ((Main)getContext()).shop.image(i);
        } else if (plain) {
            TextView label = new TextView(getContext());
            text(i, label);
            if (kind == Native.BUTTON) label.setGravity(Gravity.CENTER);
            if ("ellipsis".equals(forma.prop(i, "text-overflow")))
                label.setEllipsize(android.text.TextUtils.TruncateAt.END);
            view = label;
        } else {
            boolean across = kind == Native.ROW || catalog && "row".equals(forma.prop(i,"flex-direction"));
            LinearLayout box = !across && forma.simpleColors && "center".equals(forma.prop(i,"justify-content"))
                    ? new CenteredColumn(getContext()) : new LinearLayout(getContext());
            box.setOrientation(across ? LinearLayout.HORIZONTAL : LinearLayout.VERTICAL);
            if (across) box.setGravity(Gravity.CENTER_VERTICAL);
            for (int j=i+1; j<end && Native.parent(j) >= i; j++) {
                if (Native.parent(j) != i || Native.visible(j) == 0) continue;
                int grow = across ? Native.flex(j) : 0;
                int w = Native.width(j) > 0 ? dp(Native.width(j)) : across ? WRAP_CONTENT : MATCH_PARENT;
                int h = Native.height(j) > 0 ? dp(Native.height(j)) : WRAP_CONTENT;
                LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(grow > 0 ? 0 : w, h, grow);
                if (box.getChildCount() > 0) {
                    if (across) lp.setMarginStart(dp(Native.gap(i)));
                    else lp.topMargin = dp(Native.gap(i));
                }
                box.addView(message(j, end, row), lp);
            }
            view = box;
        }
        decorate(i,view);
        String description = decode(Native.label(i));
        if (!description.isEmpty()) view.setContentDescription(description);
        if (kind == Native.BUTTON) {
            view.setEnabled(Native.disabled(i) == 0);
            pressable(view, i, row);
            if (queue) {
                view.setTransitionName(decode(Native.domId(i)));
                if ((Native.eventMask(i)&65536)!=0) view.setOnFocusChangeListener((v,on) -> {
                    if (on) {
                        focused=v;
                        focusedNode=i;
                        focusedRow=row;
                    } else if (focused==v) focused=null;
                });
                if (forma.has(i,"reorderFor")) view.setOnTouchListener(new Move(row));
            }
        }
        return view;
    }

    private final class Move implements OnTouchListener {
        private final int row;
        private float origin;
        private boolean dragging;
        Move(int row) { this.row=row; }

        @Override public boolean onTouch(View grip, MotionEvent event) {
            int action=event.getActionMasked();
            if (action==MotionEvent.ACTION_DOWN) {
                origin=event.getRawY();
                dragging=false;
                grip.getParent().requestDisallowInterceptTouchEvent(true);
            } else if (action==MotionEvent.ACTION_MOVE) {
                if (Math.abs(event.getRawY()-origin)>dp(6)) dragging=true;
                if (dragging) {
                    int[] location=new int[2];
                    port.getLocationOnScreen(location);
                    float y=event.getRawY()-location[1];
                    if (y<dp(16) || y>port.getHeight()-dp(16)) port.scrollBy(0, y<dp(16)?-dp(20):dp(20));
                }
            } else if (action==MotionEvent.ACTION_CANCEL || action==MotionEvent.ACTION_UP) {
                grip.getParent().requestDisallowInterceptTouchEvent(false);
                if (!dragging) return false;
                grip.setPressed(false);
                if (action==MotionEvent.ACTION_UP && row<count) {
                    int[] location=new int[2];
                    port.getLocationOnScreen(location);
                    float y=event.getRawY()-location[1]+port.getScrollY();
                    int before=0;
                    while (before<count && y>=(offset(before)+offset(before+1))*.5f) ++before;
                    if (before!=row && before!=row+1 && Native.reorder(node,Native.listKey(node,row),
                            before==count ? new byte[0] : Native.listKey(node,before),Native.domId(node))!=0)
                        ((Main)getContext()).refreshRows();
                }
            }
            return dragging;
        }
    }

    private View item(int row) {
        if (Native.listBind(node, row) == 0) throw new IllegalStateException("Invalid row " + row);
        int root = node + 1, end = Native.listEnd(node);
        if (conversation || queue || notes || browse || catalog) return message(root, end, row);
        if (Native.kind(root) == Native.TEXT) {
            TextView label = new TextView(getContext());
            if (canvasRows) {
                // A plain list row inherits the same type and ink as
                // an ordinary text node on the canvas.
                label.setTextColor(forma.ink);
                label.setTextSize(16);
                label.setIncludeFontPadding(false);
            }
            text(root, label);
            decorate(root, label);
            pressable(label, root, row);
            return label;
        }
        // A card or message has one text child. Its text and decorated
        // row can share one native view even in a large eager list.
        if (end == root + 2 && Native.kind(root + 1) == Native.TEXT) {
            TextView label = new TextView(getContext());
            decorate(root, label);
            text(root + 1, label);
            forma.apply(root + 1, label);
            int gravity = forma.prop(root, "justify-content").equals("flex-end")
                    ? Gravity.BOTTOM : Gravity.CENTER_VERTICAL;
            label.setGravity(Gravity.START | gravity);
            pressable(label, root, row);
            return label;
        }
        LinearLayout box = new LinearLayout(getContext());
        box.setOrientation(Native.kind(root) == Native.ROW ? LinearLayout.HORIZONTAL : LinearLayout.VERTICAL);
        decorate(root, box);
        if (Native.kind(root) == Native.BUTTON) box.setEnabled(Native.disabled(root) == 0);
        pressable(box, root, row);
        String description = decode(Native.label(root));
        if (!description.isEmpty()) box.setContentDescription(description);
        for (int i = root + 1; i < end; i++) {
            if (Native.parent(i) != root || Native.visible(i) == 0) continue;
            View child;
            if (Native.listEnd(i) > 0) {
                Lists list = new Lists(getContext(), forma, i, this, row);
                list.mount();
                child = list;
            } else if ("scroll".equals(decode(Native.tag(i)))) {
                child = scroll(i, end, row);
            } else if (Native.kind(root) == Native.BUTTON && Native.kind(i) == Native.ROW) {
                LinearLayout line = new LinearLayout(getContext());
                line.setOrientation(LinearLayout.HORIZONTAL);
                line.setGravity(Gravity.CENTER_VERTICAL);
                children(line, i, end);
                child = line;
            } else if ("image".equals(decode(Native.tag(i))) && ((Main)getContext()).shared != null) {
                Shared.Photo photo = ((Main)getContext()).shared.new Photo();
                photo.update(i);
                child = photo;
            } else {
                TextView label = new TextView(getContext());
                text(i, label);
                if ("center".equals(forma.prop(i, "align-items"))) label.setGravity(Gravity.CENTER_VERTICAL);
                child = label;
            }
            decorate(i, child);
            int width = Native.width(i) > 0 ? dp(Native.width(i)) : MATCH_PARENT;
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(width,
                    Native.height(i) > 0 ? dp(Native.height(i)) : WRAP_CONTENT);
            if (box.getChildCount() > 0 && box.getOrientation() == LinearLayout.HORIZONTAL)
                lp.setMarginStart(dp(Native.gap(root)));
            box.addView(child, lp);
        }
        return box;
    }

    // Keep the subpixel offset of grouped shapes centered in a list row.
    private static final class CenteredColumn extends LinearLayout {
        CenteredColumn(android.content.Context context) {
            super(context);
            // Half-pixel offsets must survive ViewGroup's integer clip.
            setClipChildren(false);
        }
        @Override protected void onLayout(boolean changed, int left, int top, int right, int bottom) {
            super.onLayout(changed, left, top, right, bottom);
            if (getChildCount() == 0) return;
            View first = getChildAt(0), last = getChildAt(getChildCount() - 1);
            float extra = ((getHeight() - getPaddingTop() - getPaddingBottom()
                    - last.getBottom() + first.getTop()) & 1) * .5f;
            for (int i = 0; i < getChildCount(); i++) getChildAt(i).setTranslationY(extra);
        }
    }

    final class Rows extends ViewGroup {
        private final SparseArray<View> mounted = new SparseArray<>();
        private int lastStart = -1;
        private double above, below;

        Rows(Context context) { super(context); }

        // core-plan/src/lists.rs directional_lead and state/list/feedback/window.rs.
        // Use viewport units. A fling grows the window ahead of the reader.
        // Preserve the lead when another page changes only the content height.
        private void updateWindow(int start) {
            int step = start - lastStart;
            double travel = Math.abs((double)step) / span();
            if (lastStart < 0) {
                above = below = 1;
            } else if (travel > 3) {
                above = .25;
                below = .35;
            } else if (step != 0) {
                double ramp = Math.min(1.5, travel / .45);
                double lead = Math.max(1, Math.max(ramp, Math.min(3.2, travel * 1.35)));
                above = step < 0 ? lead : 1;
                below = step > 0 ? lead : 1;
            }
            lastStart = start;
        }

        void clear() {
            removeAllViews();
            mounted.clear();
        }

        @Override protected void onMeasure(int widthSpec, int heightSpec) {
            int width = horizontal ? extent : MeasureSpec.getSize(widthSpec);
            if ((conversation || catalog) && width != previousWidth) {
                previousWidth = width;
                extraHeight.clear();
                extent = dp(Native.listOffset(node, count));
            }
            int height = horizontal ? MeasureSpec.getSize(heightSpec) : extent;
            setMeasuredDimension(width, height);
        }

        @Override protected void onLayout(boolean changed, int x, int y, int r, int b) {
            int scroll = horizontal ? port.getScrollX() : port.getScrollY();
            show(pending >= 0 ? pending : scroll, true);
        }

        void show(int scroll, boolean layout) {
            if (count == 0 || span() <= 0 || getWidth() <= 0 || getHeight() <= 0 || !activate()) return;
            try {
                int start = Math.max(0, Math.min(scroll, extent - span()));
                if (canvasRows) updateWindow(start);
                int leading = (int)Math.ceil(span() * above);
                int trailing = (int)Math.ceil(span() * below);
                int first = virtual ? containing(Math.max(0, start - leading)) : 0;
                int end = virtual ? Math.min(count, containing(start + span() + trailing - 1) + 1) : count;
                for (int j = mounted.size() - 1; j >= 0; j--) {
                    int row = mounted.keyAt(j);
                    if (row < first || row >= end) {
                        removeViewInLayout(mounted.valueAt(j));
                        mounted.removeAt(j);
                    }
                }
                for (int j = first; j < end; j++) {
                    View child = mounted.get(j);
                    if (child == null) {
                        child = item(j);
                        mounted.put(j, child);
                        int itemWidth = horizontal ? dp(Native.width(node + 1)) : getWidth();
                        int itemHeight = horizontal ? getHeight() : offset(j + 1) - offset(j);
                        addViewInLayout(child, j - first, new ViewGroup.LayoutParams(itemWidth, itemHeight), true);
                    } else if (!layout) continue;
                    int width = horizontal ? child.getLayoutParams().width : getWidth();
                    int height = horizontal ? getHeight() : child.getLayoutParams().height;
                    if (conversation || catalog) {
                        child.measure(MeasureSpec.makeMeasureSpec(width, MeasureSpec.EXACTLY),
                                MeasureSpec.makeMeasureSpec(0, MeasureSpec.UNSPECIFIED));
                        if (child.getMeasuredHeight() > height) {
                            int difference = child.getMeasuredHeight()-height;
                            extraHeight.put(j, extraHeight.get(j,0) + difference);
                            extent += difference;
                            height = child.getMeasuredHeight();
                            child.getLayoutParams().height = height;
                            post(this::requestLayout);
                        }
                    }
                    child.measure(MeasureSpec.makeMeasureSpec(width, MeasureSpec.EXACTLY),
                            MeasureSpec.makeMeasureSpec(height, MeasureSpec.EXACTLY));
                    int startAt = offset(j);
                    int left = horizontal ? startAt : 0;
                    int top = horizontal ? 0 : startAt;
                    child.layout(left, top, left + width, top + height);
                }
                invalidate();
            } finally {
                deactivate();
            }
        }
    }
}

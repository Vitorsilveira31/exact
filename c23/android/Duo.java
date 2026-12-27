package dev.exact.c23;

import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Path;
import android.graphics.drawable.ShapeDrawable;
import android.graphics.drawable.shapes.PathShape;
import android.text.Editable;
import android.text.InputType;
import android.text.TextWatcher;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.VelocityTracker;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowInsets;
import android.view.inputmethod.EditorInfo;
import android.webkit.WebResourceRequest;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.RadioButton;
import android.widget.RadioGroup;
import android.widget.ScrollView;
import android.widget.TextView;
import java.nio.charset.StandardCharsets;

import static android.view.ViewGroup.LayoutParams.MATCH_PARENT;
import static android.view.ViewGroup.LayoutParams.WRAP_CONTENT;
import static dev.exact.c23.Native.decode;

/** Android counterpart for Duo Lab's segmented layouts and native guide controls. */
final class Duo {
    private final Main main;
    private final Forma style;
    private final View[] views;
    private final float density;
    private final boolean[] shown;
    private final boolean[] hidden;
    private View pendingFocus;
    private View dragging;
    private Bitmap alpine;
    private final int[] geometry={-1,-1,-1,-1};
    private int width,height;

    Duo(Main main,Forma style,View[] views) {
        this.main=main;
        this.style=style;
        this.views=views;
        shown=new boolean[views.length];
        hidden=new boolean[views.length];
        density=main.getResources().getDisplayMetrics().density;
        width=main.getResources().getDisplayMetrics().widthPixels;
        height=main.getResources().getDisplayMetrics().heightPixels;
    }

    private int dp(int n) { return Math.round(n*density); }

    // Paths from apps/duo-lab/assets/icons, plus the standard tab symbols.
    static Path glyph(String icon) {
        Path path=new Path();
        path.setFillType(Path.FillType.EVEN_ODD);
        String data;
        switch (icon) {
            case "symbol:icon.keyboard":
                data="M4 5h16a2 2 0 0 1 2 2v10a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2V7a2 2 0 0 1 2-2Z"
                        +"M4 7v10h16V7H4ZM5 8h2v2H5V8Zm3 0h2v2H8V8Zm3 0h2v2h-2V8Zm3 0h2v2h-2V8Zm3 0h2v2h-2V8Z"
                        +"M5 11h2v2H5v-2Zm3 0h2v2H8v-2Zm3 0h2v2h-2v-2Zm3 0h2v2h-2v-2Zm3 0h2v2h-2v-2ZM7 14h10v2H7v-2Z";
                break;
            case "symbol:icon.split":
                data="M4 4h16a2 2 0 0 1 2 2v12a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2V6a2 2 0 0 1 2-2Zm0 2v12h7V6H4Zm9 0v12h7V6h-7Z";
                break;
            case "symbol:icon.next":
                data="M13.3 5.3a1 1 0 0 1 1.4 0l6 6a1 1 0 0 1 0 1.4l-6 6a1 1 0 0 1-1.4-1.4l4.3-4.3H4a1 1 0 1 1 0-2h13.6l-4.3-4.3a1 1 0 0 1 0-1.4Z";
                break;
            case "symbol:layers":
                data="M12 2 23 8 12 14 1 8ZM12 4.3 5 8 12 11.7 19 8ZM1 12 3 11 12 16 21 11 23 12 12 18ZM1 16 3 15 12 20 21 15 23 16 12 22Z";
                break;
            case "symbol:document":
                data="M4 2H14L20 8V22H4ZM6 4H13V9H18V20H6ZM8 11H16V13H8ZM8 15H16V17H8Z";
                break;
            case "symbol:book":
                data="M1 4C4 3 8 3 12 5C16 3 20 3 23 4V21C20 20 16 20 12 22C8 20 4 20 1 21Z"
                        +"M3 6V18C6 17 8 18 11 19V7C8 6 6 5 3 6ZM13 7V19C16 18 18 17 21 18V6C18 5 16 6 13 7Z";
                break;
            case "symbol:photo":
                data="M2 3H22V21H2ZM4 5V19H20V5ZM5 17L10 10L14 15L16 12L19 17Z";
                path.addCircle(16,8,1.6f,Path.Direction.CW);
                break;
            case "symbol:more":
                for (int j=6;j<=18;j+=6) path.addCircle(j,12,2,Path.Direction.CW);
                return path;
            default: return path;
        }
        Svg.pathData(path,data);
        return path;
    }

    private ShapeDrawable drawable(String name) {
        ShapeDrawable result=new ShapeDrawable(new PathShape(glyph(name),24,24));
        result.setIntrinsicWidth(dp(24));
        result.setIntrinsicHeight(dp(24));
        result.getPaint().setColor(style.color(0,"AccentColor"));
        return result;
    }

    // The guide-list example embeds one immutable HTML document. Its own
    // inline script reads CSS insets. It has no native bridge or URL access.
    private final class Guide extends ScrollView {
        final String[] keys={"automatic","none","safe-area","layout-margins","readable-content"};
        final LinearLayout body=new LinearLayout(main);
        final RadioGroup choices=new RadioGroup(main);
        WebView guest;

        Guide(int i) {
            super(main);
            body.setOrientation(LinearLayout.VERTICAL);
            addView(body,MATCH_PARENT,WRAP_CONTENT);
            choices.setPadding(dp(16),0,dp(16),0);
            body.addView(choices,MATCH_PARENT,WRAP_CONTENT);
            String[] titles={"Automatic","None","Safe area","Layout margins","Readable content"};
            for (int j=0;j<keys.length;j++) {
                String key=keys[j];
                RadioButton button=new RadioButton(main);
                button.setText(titles[j]);
                button.setOnClickListener(v -> send(i,key));
                choices.addView(button,MATCH_PARENT,dp(44));
            }
        }

        void update(int i) {
            String reference=style.prop(i,"reference");
            for (int j=0;j<keys.length;j++) if (reference.equals(keys[j]))
                choices.check(choices.getChildAt(j).getId());
            if (guest==null) {
                String page=style.prop(i,"page");
                if (page.isEmpty()) return;
                guest=new WebView(main);
                guest.setTag("sa-native-web");
                guest.getSettings().setBlockNetworkLoads(true);
                guest.getSettings().setAllowFileAccess(false);
                guest.getSettings().setAllowContentAccess(false);
                guest.getSettings().setJavaScriptEnabled(true);
                guest.setWebViewClient(new WebViewClient() {
                    @Override public boolean shouldOverrideUrlLoading(WebView view,WebResourceRequest request) {
                        return true;
                    }
                });
                body.addView(guest,MATCH_PARENT,dp(160));
                guest.loadData(android.util.Base64.encodeToString(page.getBytes(StandardCharsets.UTF_8),
                        android.util.Base64.NO_WRAP),"text/html; charset=utf-8","base64");
            }
            int side="layout-margins".equals(reference) ? dp(16)
                    : "readable-content".equals(reference)?Math.max(dp(16),(width-dp(640))/2):0;
            LinearLayout.LayoutParams lp=(LinearLayout.LayoutParams)guest.getLayoutParams();
            if (lp.leftMargin!=side) {
                lp.leftMargin=lp.rightMargin=side;
                guest.setLayoutParams(lp);
            }
        }

        void destroy() {
            if (guest==null) return;
            body.removeView(guest);
            guest.destroy();
        }
    }

    /** Native peer of guide-segments. No change event on a programmatic sync. */
    private final class Segments extends RadioGroup {
        final RadioButton list=new RadioButton(main),summary=new RadioButton(main);
        Segments(int i) {
            super(main);
            setOrientation(HORIZONTAL);
            list.setText("List");
            summary.setText("Summary");
            addView(list,new LayoutParams(0,MATCH_PARENT,1));
            addView(summary,new LayoutParams(0,MATCH_PARENT,1));
            list.setOnClickListener(v -> send(i,"false"));
            summary.setOnClickListener(v -> send(i,"true"));
        }

        void update(int i) {
            boolean active="true".equals(style.prop(i,"summary"));
            check((active?summary:list).getId());
        }
    }

    private final class Search extends LinearLayout {
        final EditText input;
        private final boolean query;
        private boolean writing;

        Search(int i,boolean query) {
            super(main);
            this.query=query;
            setGravity(Gravity.TOP);
            input=new EditText(main);
            input.setInputType(InputType.TYPE_CLASS_TEXT);
            input.setSingleLine(true);
            input.setImeOptions(EditorInfo.IME_ACTION_SEARCH);
            addView(input,MATCH_PARENT,WRAP_CONTENT);
            if (query) input.addTextChangedListener(new TextWatcher() {
                public void beforeTextChanged(CharSequence text,int start,int count,int after) {}
                public void onTextChanged(CharSequence text,int start,int before,int count) {}
                public void afterTextChanged(Editable text) {
                    if (!writing) send(i,text.toString());
                }
            });
        }

        void update(int i) {
            String prompt=style.prop(i,"prompt");
            input.setHint(prompt.isEmpty()?decode(Native.placeholder(i)):prompt);
            if (!query) return;
            String text=style.has(i,"text")?style.prop(i,"text"):decode(Native.text(i));
            if (!text.contentEquals(input.getText())) {
                writing=true;
                input.setText(text);
                input.setSelection(text.length());
                writing=false;
            }
        }
    }

    private void send(int i,String value) {
        Native.clock();
        if (Native.input(i,value.getBytes(StandardCharsets.UTF_8))!=0) main.refreshRows();
    }

    View create(int i) {
        String tag=decode(Native.tag(i));
        if ("sa-geometry-route".equals(decode(Native.domId(i)))) {
            LinearLayout panel=new LinearLayout(main) {
                @Override protected void onMeasure(int w,int h) {
                    sizeTile(MeasureSpec.getSize(w),MeasureSpec.getSize(h));
                    super.onMeasure(w,h);
                }
            };
            panel.setOrientation(LinearLayout.VERTICAL);
            return panel;
        }
        if ("guide-list".equals(tag)) return new Guide(i);
        if ("guide-segments".equals(tag)) return new Segments(i);
        if ("guide-search".equals(tag) || "guide-query".equals(tag)) return new Search(i,tag.equals("guide-query"));
        if ("image".equals(tag)) {
            ImageView image=new ImageView(main);
            image.setImageDrawable(drawable(decode(Native.icon(i))));
            return image;
        }
        if ("scroll".equals(tag) && ("auto".equals(style.prop(i,"overflow-x"))
                || "scroll".equals(style.prop(i,"overflow-x"))))
            return new Shared.Tray(main,style.prop(i,"scroll-snap-type").startsWith("x "));
        if ("header".equals(tag) && !"section".equals(decode(Native.tag(Native.parent(i))))) {
            LinearLayout header=new LinearLayout(main);
            header.setOrientation(LinearLayout.HORIZONTAL);
            header.setGravity(Gravity.CENTER_VERTICAL);
            header.setMinimumHeight(dp(48));
            return header;
        }
        return null;
    }

    /** Always position the sheet against the measured route. The IME and
     * navigation bar can consume part of the viewport after a focus change. */
    private final class Layer extends FrameLayout {
        Layer() { super(main); }
        @Override protected void onMeasure(int ws,int hs) {
            int w=MeasureSpec.getSize(ws),h=MeasureSpec.getSize(hs);
            for (int j=1;j<getChildCount();j++) {
                View child=getChildAt(j);
                if (child.getVisibility()==GONE) continue;
                LayoutParams lp=(LayoutParams)child.getLayoutParams();
                if ("note-sheet".equals(child.getTag())) {
                    lp.height=Math.max(0,Math.min(lp.height,h-dp(72)));
                    if (lp.width>0) lp.width=Math.min(lp.width,w);
                } else if ("pane-detail".equals(child.getTag())) {
                    if ((lp.gravity&Gravity.HORIZONTAL_GRAVITY_MASK)==Gravity.RIGHT) lp.width=w-w/2;
                    else if ((lp.gravity&Gravity.VERTICAL_GRAVITY_MASK)==Gravity.BOTTOM) {
                        lp.height=h-h/2;
                        View first=getChildAt(0).findViewWithTag("pane-list");
                        if (first!=null && first.getLayoutParams().height!=h/2) {
                            first.getLayoutParams().height=h/2;
                            getChildAt(0).forceLayout();
                        }
                    }
                }
            }
            super.onMeasure(ws,hs);
        }
    }

    FrameLayout layer(int i) { return new Layer(); }

    FrameLayout.LayoutParams params(int i,int extent) {
        if (Native.inset(i)!=0 || "0px".equals(style.prop(i,"top")) && "0px".equals(style.prop(i,"bottom")))
            extent=MATCH_PARENT;
        int gravity=style.has(i,"bottom") ? Gravity.BOTTOM : Gravity.TOP;
        return new FrameLayout.LayoutParams(MATCH_PARENT,extent,gravity);
    }

    void prepare(int i,View view) {
        switch (decode(Native.domId(i))) {
            case "sa-geometry-route": geometry[0]=i; break;
            case "sa-geometry-units": geometry[1]=i; break;
            case "sa-geometry-caption": geometry[2]=i; break;
            case "sa-geometry-scroll": geometry[3]=i; break;
        }
        if ("sa-geometry-measure".equals(decode(Native.id(i)))) view.setOnClickListener(v -> {
            int[] origin=new int[2],point=new int[2];
            views[0].getLocationInWindow(origin);
            for (int node:geometry) if (node>=0 && Native.visible(node)!=0) {
                View sample=views[node];
                sample.getLocationInWindow(point);
                Native.duoFrame(node,(point[0]-origin[0])/density,(point[1]-origin[1])/density,
                        sample.getWidth()/density,sample.getHeight()/density);
            }
            Native.clock();
            if (Native.press(i)!=0) main.refreshRows();
        });
        if (view instanceof Material.RichButton) {
            LinearLayout box=(LinearLayout)view;
            boolean vertical="column".equals(style.prop(i,"flex-direction"));
            box.setOrientation(vertical ? LinearLayout.VERTICAL : LinearLayout.HORIZONTAL);
            box.setGravity(vertical ? Gravity.START : Gravity.CENTER);
            box.setMinimumHeight(dp(40));
        }
        if (view instanceof Material.Tab) {
            TextView tab=(TextView)view;
            tab.setTextSize(TypedValue.COMPLEX_UNIT_SP,11);
            tab.setMinimumHeight(dp(64));
        } else if (view instanceof TextView && Native.kind(i)==Native.BUTTON) {
            String icon=decode(Native.icon(i));
            if (icon.startsWith("symbol:icon.")) {
                TextView button=(TextView)view;
                button.setCompoundDrawablesWithIntrinsicBounds(drawable(icon),null,null,null);
                button.setMinimumWidth(dp(44));
                button.setMinWidth(dp(44));
            }
        }
        if (view instanceof EditText) {
            View.OnFocusChangeListener previous=view.getOnFocusChangeListener();
            view.setOnFocusChangeListener((v,focused) -> {
                if (previous!=null) previous.onFocusChange(v,focused);
                Native.clock();
                if (Native.duoFocus(i,focused?1:0)!=0) main.refreshRows();
            });
        }
        if (style.has(i,"heightDragFor")) view.setOnTouchListener(new Handle(i));
    }

    private void sizeTile(int w,int h) {
        if (geometry[1]<0 || w<=0 || h<=0) return;
        View tile=views[geometry[1]];
        ViewGroup.LayoutParams lp=tile.getLayoutParams();
        if (lp.width==w/2 && lp.height==h/10) return;
        lp.width=w/2;
        lp.height=h/10;
        tile.setLayoutParams(lp);
    }

    private final class Handle implements View.OnTouchListener {
        final int node;
        float origin;
        int initial;
        VelocityTracker tracker;
        Handle(int i) { node=i; }

        @Override public boolean onTouch(View view,MotionEvent e) {
            int action=e.getActionMasked();
            if (action==MotionEvent.ACTION_DOWN) {
                if (tracker!=null) tracker.recycle();
                tracker=VelocityTracker.obtain();
                dragging=views[Native.parent(node)];
                origin=e.getRawY();
                initial=dragging.getHeight();
                view.getParent().requestDisallowInterceptTouchEvent(true);
            }
            if (dragging==null || tracker==null) return false;
            MotionEvent raw=MotionEvent.obtain(e);
            raw.offsetLocation(0,e.getRawY()-e.getY());
            tracker.addMovement(raw);
            raw.recycle();
            if (action==MotionEvent.ACTION_MOVE || action==MotionEvent.ACTION_UP) {
                ViewGroup.LayoutParams lp=dragging.getLayoutParams();
                lp.height=Math.max(dp(96),Math.round(initial+origin-e.getRawY()));
                dragging.setLayoutParams(lp);
            }
            if (action==MotionEvent.ACTION_UP || action==MotionEvent.ACTION_CANCEL) {
                tracker.computeCurrentVelocity(1000);
                float speed=-tracker.getYVelocity()/density;
                int h=dragging.getLayoutParams().height;
                tracker.recycle();
                tracker=null;
                dragging=null;
                view.getParent().requestDisallowInterceptTouchEvent(false);
                Native.clock();
                if (action==MotionEvent.ACTION_UP) Native.gesture(node,7,0,h/density,1,0,speed,0);
                main.refreshRows();
            }
            return true;
        }
    }

    void viewport(int w,int h) {
        if (w>0 && h>0) { width=w; height=h; }
    }

    private void overlay(int i,View view,FrameLayout.LayoutParams lp) {
        int w=MATCH_PARENT,h=MATCH_PARENT,gravity=Gravity.TOP;
        if ("note-sheet".equals(view.getTag())) {
            int desired=Native.height(i)>0 ? dp(Native.height(i)) :
                    Math.round(Forma.number(style.prop(i,"height"))*density);
            h=dragging==view ? lp.height : Math.max(dp(96),desired);
            boolean split=style.prop(i,"left").contains("viewport-segment-left");
            w=split ? width-width/2 : Math.min(width,dp(480));
            gravity=Gravity.BOTTOM|(split ? Gravity.RIGHT : Gravity.CENTER_HORIZONTAL);
        } else if ("pane-detail".equals(view.getTag())) {
            boolean across=style.prop(i,"left").contains("viewport-segment-left")
                    || style.prop(i,"left").equals("50%");
            gravity=across ? Gravity.RIGHT : Gravity.BOTTOM;
            if (across) w=width-width/2;
            else h=height-height/2;
        } else if (Native.inset(i)==0 && Native.height(i)>0) {
            h=dp(Native.height(i));
            if (style.has(i,"bottom")) gravity=Gravity.BOTTOM;
        }
        if (lp.width!=w || lp.height!=h || lp.gravity!=gravity) {
            lp.width=w; lp.height=h; lp.gravity=gravity;
            view.setLayoutParams(lp);
        }
    }

    private void flow(int i,View view,LinearLayout.LayoutParams lp) {
        if (!(view.getParent() instanceof LinearLayout)) return;
        LinearLayout parent=(LinearLayout)view.getParent();
        boolean row=parent.getOrientation()==LinearLayout.HORIZONTAL;
        String wide=style.prop(i,"width"),tall=style.prop(i,"height");
        int w=lp.width,h=lp.height;
        float grow=lp.weight;
        if ("pane-list".equals(view.getTag())) {
            if (wide.equals("50%") || wide.contains("viewport-segment-width")) w=width/2;
            if (tall.contains("viewport-segment-height")) h=height/2;
        }
        if (view instanceof ScrollView && (Native.flex(i)>0 || style.prop(i,"flex").startsWith("1 "))) {
            w=row?0:MATCH_PARENT;
            h=row?MATCH_PARENT:0;
            grow=1;
        }
        String margin=style.prop(i,"margin-left");
        if (margin.contains("480px")) {
            int side=Math.max(0,(width-dp(480))/2);
            lp.leftMargin=lp.rightMargin=side;
        }
        if (w!=lp.width || h!=lp.height || grow!=lp.weight) {
            lp.width=w; lp.height=h; lp.weight=grow;
            view.setLayoutParams(lp);
        }
    }

    private int padding(int i,String key,int fallback) {
        String raw=style.prop(i,key);
        if (raw.contains("16px") && raw.contains("env(")) return dp(16);
        if (raw.contains("8px") && raw.contains("env(")) return dp(8);
        if (raw.contains("viewport-segment-left")) return width/2;
        return fallback;
    }

    void update(int i,View view) {
        if (view instanceof ImageView && "assets/alpine-water.png".equals(decode(Native.text(i)))) {
            if (alpine==null) {
                byte[] asset=Native.asset(i);
                if (asset!=null) alpine=BitmapFactory.decodeByteArray(asset,0,asset.length);
            }
            ImageView image=(ImageView)view;
            image.setScaleType(ImageView.ScaleType.CENTER_CROP);
            image.setImageBitmap(alpine);
        }
        if (view instanceof Guide) ((Guide)view).update(i);
        if (view instanceof Segments) ((Segments)view).update(i);
        if (view instanceof Search) ((Search)view).update(i);
        if (view instanceof Shared.Tray) ((Shared.Tray)view).update(i,style);
        if (view instanceof EditText && !shown[i] && "true".equals(style.prop(i,"autofocus")))
            pendingFocus=view;
        shown[i]=true;
        if ("none".equals(style.prop(i,"display"))) {
            view.setVisibility(View.GONE);
            view.setTag(null);
            return;
        }
        ViewGroup.LayoutParams lp=view.getLayoutParams();
        if (lp instanceof LinearLayout.LayoutParams) flow(i,view,(LinearLayout.LayoutParams)lp);
        else if (lp instanceof FrameLayout.LayoutParams && Native.absolute(i)!=0)
            overlay(i,view,(FrameLayout.LayoutParams)lp);
        int l=padding(i,"padding-left",view.getPaddingLeft());
        int r=padding(i,"padding-right",view.getPaddingRight());
        int t=padding(i,"padding-top",view.getPaddingTop());
        int b=padding(i,"padding-bottom",view.getPaddingBottom());
        if (l!=view.getPaddingLeft() || r!=view.getPaddingRight()
                || t!=view.getPaddingTop() || b!=view.getPaddingBottom()) view.setPadding(l,t,r,b);
    }

    // A tab change can leave thousands of mounted views inactive. Avoid
    // dispatching setters to them again on every edit in a different tab.
    boolean skipInactive(int i,boolean visible) {
        if (visible) {
            hidden[i]=false;
            return false;
        }
        if (hidden[i]) return true;
        hidden[i]=true;
        shown[i]=false;
        return false;
    }

    void destroy() {
        for (View view:views) if (view instanceof Guide) ((Guide)view).destroy();
    }

    void sync() {
        View focus=pendingFocus;
        pendingFocus=null;
        if (Native.duoTakeBlur()!=0) {
            views[0].setFocusableInTouchMode(true);
            views[0].requestFocus();
            main.getWindow().getInsetsController().hide(WindowInsets.Type.ime());
        } else if (focus!=null) focus.post(() -> {
            if (!focus.isShown()) return;
            focus.requestFocus();
            main.getWindow().getInsetsController().show(WindowInsets.Type.ime());
        });
    }
}

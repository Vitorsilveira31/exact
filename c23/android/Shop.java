package dev.exact.c23;

import android.text.InputType;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.inputmethod.EditorInfo;
import android.widget.Button;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import java.nio.charset.StandardCharsets;

import static android.view.ViewGroup.LayoutParams.MATCH_PARENT;
import static android.view.ViewGroup.LayoutParams.WRAP_CONTENT;
import static dev.exact.c23.Native.decode;

/** Storefront widgets. The bundled catalog and cart are owned by the C runtime. */
final class Shop {
    private final Main main;
    private final Forma style;
    private final float density;

    Shop(Main main,Forma style) {
        this.main=main;
        this.style=style;
        density=main.getResources().getDisplayMetrics().density;
    }

    private int px(int i,String key) {
        return Math.round(Forma.number(style.prop(i,key))*density);
    }

    private int dp(int n) { return Math.round(n*density); }

    // Mirror the app's item-entry module. Editing this field must not start
    // the name search until the user submits the code.
    final class Entry extends LinearLayout {
        final EditText field;
        Entry(int i) {
            super(main);
            field=new EditText(main);
            field.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
            field.setSingleLine(true);
            field.setImeOptions(EditorInfo.IME_ACTION_SEARCH);
            field.setOnEditorActionListener((v,action,key) -> {
                boolean search=action==EditorInfo.IME_ACTION_SEARCH;
                boolean enter=key!=null && key.getKeyCode()==KeyEvent.KEYCODE_ENTER;
                if (search && key==null || enter && key.getAction()==KeyEvent.ACTION_UP) submit(i);
                return search || enter;
            });
            addView(field,new LayoutParams(0,MATCH_PARENT,1));
            Button button=new Button(main);
            button.setText("Search");
            button.setOnClickListener(v -> submit(i));
            addView(button,WRAP_CONTENT,MATCH_PARENT);
        }

        private void submit(int i) {
            Native.clock();
            Native.input(i,field.getText().toString().getBytes(StandardCharsets.UTF_8));
            main.refreshRows();
        }
    }

    private static int portraitHeight(int w,int h) {
        int height=View.MeasureSpec.getSize(w)*4/3;
        return View.MeasureSpec.makeMeasureSpec(View.resolveSize(height,h),View.MeasureSpec.EXACTLY);
    }

    // The fixtures only supply reserved-domain URLs. Reserve the original
    // image boxes, including the product gallery's 3:4 aspect ratio.
    View image(int i) {
        boolean portrait=style.has(i,"aspect-ratio");
        View result=new View(main) {
            @Override protected void onMeasure(int w,int h) {
                super.onMeasure(w,portrait ? portraitHeight(w,h) : h);
            }
        };
        result.setContentDescription(style.prop(i,"alt"));
        result.setBackgroundColor(0xfff4f1ec);
        return result;
    }

    FrameLayout layer(int i) {
        if (!style.has(i,"aspect-ratio")) return new FrameLayout(main);
        return new FrameLayout(main) {
            @Override protected void onMeasure(int w,int h) {
                super.onMeasure(w,portraitHeight(w,h));
            }
        };
    }

    FrameLayout.LayoutParams params(int i,int height) {
        if (Native.inset(i)!=0) return new FrameLayout.LayoutParams(MATCH_PARENT,MATCH_PARENT);
        boolean badge=style.prop(i,"left").startsWith("calc(");
        int width=badge ? WRAP_CONTENT : Native.width(i)>0 ? dp(Native.width(i)) : MATCH_PARENT;
        int gravity=style.has(i,"bottom") ? Gravity.BOTTOM : Gravity.TOP;
        FrameLayout.LayoutParams lp=new FrameLayout.LayoutParams(width,height,
                gravity | (badge ? Gravity.CENTER_HORIZONTAL : Gravity.START));
        lp.topMargin=px(i,"top");
        lp.bottomMargin=px(i,"bottom");
        lp.leftMargin=badge ? dp(15) : px(i,"left");
        return lp;
    }

    private final class Gallery extends Shared.Tray {
        Gallery(int i) {
            super(main,true);
            setOnScrollChangeListener((v,x,y,oldX,oldY) -> {
                if (v.getWidth()>0 && Native.shopScroll(i,x/density,v.getWidth()/density)!=0)
                    main.refreshRows();
            });
        }

        // HorizontalScrollView measures its children without a width limit.
        // Each image uses the viewport width, even on the first layout pass.
        @Override protected void onMeasure(int w,int h) {
            if (content.getChildAt(0) instanceof LinearLayout) {
                LinearLayout row=(LinearLayout)content.getChildAt(0);
                int width=MeasureSpec.getSize(w);
                for (int j=0;j<row.getChildCount();j++) {
                    View picture=row.getChildAt(j);
                    ViewGroup.LayoutParams lp=picture.getLayoutParams();
                    if (lp.width==width) continue;
                    lp.width=width;
                    row.forceLayout();
                    content.forceLayout();
                }
            }
            super.onMeasure(w,h);
        }
    }

    View create(int i) {
        String tag=decode(Native.tag(i));
        if ("item-entry".equals(tag)) return new Entry(i);
        if ("image".equals(tag)) return image(i);
        if ("tablist".equals(decode(Native.role(i)))) return new LinearLayout(main);
        if ("grid".equals(style.prop(i,"display"))) {
            Orientation.Wrap grid=new Orientation.Wrap(main,px(i,"column-gap"),px(i,"row-gap"));
            grid.columns=2;
            return grid;
        }
        if ("scroll".equals(tag) && "auto".equals(style.prop(i,"overflow-x"))) {
            boolean snap=style.prop(i,"scroll-snap-type").startsWith("x ");
            return snap ? new Gallery(i) : new Shared.Tray(main);
        }
        return null;
    }

    void prepare(int i,View view) {
        if (Native.kind(i)!=Native.BUTTON || Native.richButton(i)==0) return;
        View button=view;
        if (view instanceof FrameLayout) {
            button=((FrameLayout)view).getChildAt(0);
            final View wrapped=button;
            view.setOnClickListener(v -> wrapped.performClick());
        }
        if (!(button instanceof LinearLayout)) return;
        LinearLayout box=(LinearLayout)button;
        boolean horizontal="row".equals(style.prop(i,"flex-direction"));
        box.setOrientation(horizontal ? LinearLayout.HORIZONTAL : LinearLayout.VERTICAL);
        box.setMinimumHeight(0);
        if ("center".equals(style.prop(i,"align-items"))) box.setGravity(Gravity.CENTER);
        else box.setGravity(Gravity.START | Gravity.TOP);
    }

    void update(int i,View view) {
        if (view instanceof Entry) ((Entry)view).field.setHint(decode(Native.placeholder(i)));
        if ("image".equals(decode(Native.tag(i)))) view.setContentDescription(style.prop(i,"alt"));
        if ("tab".equals(decode(Native.role(i)))) view.setSelected(Native.selected(i)!=0);
        if ("checkout".equals(view.getTag())) {
            view.setOnClickListener(null);
            view.setClickable(false);
            view.setEnabled(false);
        }
        if (view instanceof Shared.Tray) ((Shared.Tray)view).update(i,style);
        String bottom=style.prop(i,"padding-bottom");
        if (bottom.startsWith("calc(")) {
            int end=bottom.indexOf("px");
            if (end>5) view.setPadding(view.getPaddingLeft(),view.getPaddingTop(),view.getPaddingRight(),
                    Math.round(Forma.number(bottom.substring(5,end))*density));
        }
        if (style.has(i,"margin-left") && view.getLayoutParams() instanceof LinearLayout.LayoutParams) {
            LinearLayout.LayoutParams lp=(LinearLayout.LayoutParams)view.getLayoutParams();
            lp.leftMargin=px(i,"margin-left");
            lp.rightMargin=px(i,"margin-right");
        }
    }
}

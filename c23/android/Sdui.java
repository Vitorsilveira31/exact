package dev.exact.c23;

import android.content.Context;
import android.content.res.ColorStateList;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.text.SpannableStringBuilder;
import android.text.Spanned;
import android.text.style.RelativeSizeSpan;
import android.text.style.SuperscriptSpan;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.widget.Button;
import android.widget.EditText;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.SeekBar;
import android.widget.TextView;
import java.util.Locale;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;
import static android.view.ViewGroup.LayoutParams.MATCH_PARENT;
import static android.view.ViewGroup.LayoutParams.WRAP_CONTENT;
import static dev.exact.c23.Native.decode;

/** Native views for the bundled showcase only. C owns the feed revisions,
 * widget values, slider ranges and quiz. Android owns the scratchpad. */
final class Sdui extends LinearLayout {
    private static final int INK=0xff0f172a, MUTED=0xff64748b, BLUE=0xff2563eb;
    private final String id;
    private final TextView[] slots = new TextView[10];
    private int localClicks;
    private Button emit, restart;
    private final SeekBar[] sliders = new SeekBar[3];
    private TextView monthly, interest;
    private Chart chart;

    static View mount(Context c, int i) {
        String tag=decode(Native.tag(i));
        if (!tag.equals("remote-surface") && !tag.equals("widget-surface")) return null;
        String id=decode(Native.domId(i));
        switch (id) {
            case "showcase-feed": case "mortgage": case "quiz": case "visuals":
                return new Sdui(c,id);
            default: return null; // Keep the Contract's closed artifact preview.
        }
    }

    private int dp(int value) {
        return Math.round(value*getResources().getDisplayMetrics().density);
    }

    private Sdui(Context c, String id) {
        super(c);
        this.id=id;
        setOrientation(VERTICAL);
        switch (id) {
            case "showcase-feed": feed(); break;
            case "mortgage": mortgage(); break;
            case "quiz": quiz(); break;
            case "visuals":
                try { visuals(new JSONObject(decode(Native.demoData(3)))); }
                catch (JSONException invalid) { throw new IllegalStateException(invalid); }
                break;
        }
    }

    private GradientDrawable box(int fill, int stroke) {
        GradientDrawable shape=new GradientDrawable();
        shape.setColor(fill);
        shape.setStroke(dp(1),stroke);
        shape.setCornerRadius(dp(10));
        return shape;
    }

    private LinearLayout card() {
        LinearLayout c=new LinearLayout(getContext());
        c.setOrientation(VERTICAL);
        c.setBackground(box(0xffffffff,0xffe2e8f0));
        c.setPadding(dp(14),dp(12),dp(14),dp(12));
        LayoutParams lp=new LayoutParams(MATCH_PARENT,WRAP_CONTENT);
        if (getChildCount()>0) lp.topMargin=dp(12);
        addView(c,lp);
        return c;
    }

    private TextView label(LinearLayout parent,String tag,CharSequence text,int size,int color) {
        TextView t=new TextView(getContext());
        t.setTextSize(size);
        t.setTextColor(color);
        if (size>=16) t.setTypeface(Typeface.DEFAULT_BOLD);
        t.setTag(tag);
        t.setText(text);
        t.setPadding(0,dp(4),0,dp(4));
        parent.addView(t,MATCH_PARENT,WRAP_CONTENT);
        return t;
    }

    private Button button(LinearLayout parent,String tag,String caption,int kind) {
        Button b=new Button(getContext());
        b.setTag(tag);
        b.setAllCaps(false);
        b.setTextSize(14);
        b.setTextColor(kind==1 || kind==7 ? BLUE : INK);
        b.setBackgroundTintList(ColorStateList.valueOf(kind==1 || kind==7 ? 0xffdbeafe : 0xfff1f5f9));
        b.setText(caption);
        b.setSingleLine(false);
        b.setOnClickListener(v -> {
            if (kind==0) b.setText("Local Island Clicks: "+(++localClicks));
            else if (Native.demoAction(kind)) sync();
        });
        parent.addView(b,parent instanceof Orientation.Wrap ? WRAP_CONTENT : MATCH_PARENT,WRAP_CONTENT);
        return b;
    }

    private void feed() {
        LinearLayout header=card();
        slots[0]=label(header,"headline","",20,INK);
        slots[1]=label(header,"summary","",13,MUTED);
        LinearLayout island=card();
        label(island,null,"Client Island: NoteScratchpad (survives X3RS refreshes)",16,INK);
        slots[2]=label(island,"island_status","",15,BLUE);
        slots[2].setBackgroundColor(0xffeff6ff);
        EditText note=new EditText(getContext());
        note.setTag("scratch");
        note.setHint("Type local note — survives server refresh...");
        note.setHintTextColor(MUTED);
        note.setTextColor(INK);
        note.setTextSize(15);
        island.addView(note,MATCH_PARENT,WRAP_CONTENT);
        button(island,"local-clicks","Local Island Clicks: 0",0);
        Orientation.Wrap actions=new Orientation.Wrap(getContext(),dp(8));
        addView(actions,MATCH_PARENT,WRAP_CONTENT);
        button(actions,"bump_counter","Server Action (+1)",1);
        button(actions,"refresh_feed","Refresh X3RS Screen",2);
        slots[3]=button(actions,"toggle_unknown","",3);
        slots[4]=label(this,"fallback","",13,0xff9a3412);
        slots[4].setBackgroundColor(0xffffedd5);
    }

    private void quiz() {
        LinearLayout q=card();
        slots[8]=label(q,"status","",14,MUTED);
        slots[5]=label(q,"qtext","",17,INK);
        slots[6]=button(q,"btn_a","",4);
        slots[7]=button(q,"btn_b","",5);
        emit=button(q,"btn_emit","Emit Score WidgetEvent",7);
        restart=button(q,"btn_reset","Restart Quiz",6);
        slots[9]=label(q,"quiz-event","",13,MUTED);
    }

    private static final double[] MIN={50000,3,10}, STEP={10000,.25,5};
    private static final int[] TICKS={95,28,4};
    private static final String[] CELLS={"loan","apr","years"};

    private void mortgage() {
        LinearLayout c=card();
        for (int i=0;i<3;i++) {
            int key=i;
            slots[i]=label(c,"l_"+CELLS[i],"",16,INK);
            SeekBar s=sliders[i]=new SeekBar(getContext());
            s.setTag("s_"+CELLS[i]);
            s.setMax(TICKS[i]);
            s.setThumbTintList(ColorStateList.valueOf(BLUE));
            s.setProgressTintList(ColorStateList.valueOf(BLUE));
            s.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
                public void onProgressChanged(SeekBar view,int tick,boolean user) {
                    if (user && Native.demoSlider(key,MIN[key]+STEP[key]*tick)) sync();
                }
                public void onStartTrackingTouch(SeekBar view) {}
                public void onStopTrackingTouch(SeekBar view) {}
            });
            c.addView(s,MATCH_PARENT,dp(44));
        }
        label(c,null,"Monthly payment",13,MUTED);
        monthly=label(c,"k_pmt","",23,BLUE);
        monthly.setBackgroundColor(0xffeff6ff);
        label(c,null,"Total interest",13,MUTED);
        interest=label(c,"k_int","",22,INK);
        interest.setBackgroundColor(0xfff1f5f9);
        c.addView(chart=new Chart(),MATCH_PARENT,dp(200));
        chart.scrub=label(c,"scrub","Touch & drag chart for 120 Hz scrub reticle (0 engine wakes)",11,MUTED);
    }

    private String text(int n) { return decode(Native.demoText(n)); }

    void sync() {
        switch (id) {
            case "showcase-feed":
                for (int i=0;i<5;i++) slots[i].setText(text(i));
                slots[4].setVisibility(slots[4].length()==0 ? GONE : VISIBLE);
                break;
            case "quiz":
                boolean done=Native.demoValue(5)>=3;
                for (int i=5;i<=9;i++) {
                    slots[i].setText((i==6?"A: ":i==7?"B: ":"")+text(i));
                    slots[i].setVisibility(done && i<=7 ? GONE : VISIBLE);
                }
                emit.setVisibility(done ? VISIBLE : GONE);
                restart.setVisibility(done ? VISIBLE : GONE);
                break;
            case "mortgage":
                double loan=Native.demoValue(0), apr=Native.demoValue(1), years=Native.demoValue(2);
                slots[0].setText("Loan amount: $"+(int)loan);
                slots[1].setText("Interest rate: "+apr+"% APR");
                slots[2].setText("Loan term: "+(int)years+" years");
                for (int i=0;i<sliders.length;i++) {
                    sliders[i].setProgress((int)Math.round((Native.demoValue(i)-MIN[i])/STEP[i]));
                    sliders[i].setContentDescription(slots[i].getText());
                }
                monthly.setText(String.format(Locale.US,"$%,.2f",Native.demoValue(3)));
                interest.setText(String.format(Locale.US,"$%,.2f",Native.demoValue(4)));
                chart.years=(int)years;
                chart.setContentDescription(slots[0].getText()+", "+slots[2].getText());
                chart.invalidate();
                break;
        }
    }

    // The demo series uses y = loan * (1 - year / years), from 1 to years.
    private final class Chart extends View {
        private final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Path area=new Path();
        private TextView scrub;
        private int years;
        private float point=-1;

        Chart() {
            super(Sdui.this.getContext());
            setTag("c_amort");
            setBackgroundColor(0xfff1f5f9);
        }
        @Override public boolean onTouchEvent(MotionEvent e) {
            switch (e.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    getParent().requestDisallowInterceptTouchEvent(true);
                    break;
                case MotionEvent.ACTION_CANCEL: case MotionEvent.ACTION_UP:
                    getParent().requestDisallowInterceptTouchEvent(false);
                    point=-1;
                    invalidate();
                    return true;
            }
            point=Math.min(1,Math.max(0,e.getX()/Math.max(1,getWidth())));
            scrub.setText("Scrubbing point "+(Math.round(point*(years-1))+1)+" (0 engine wakes)");
            invalidate();
            return true;
        }

        @Override protected void onDraw(Canvas c) {
            float w=getWidth(), h=getHeight();
            area.reset();
            area.moveTo(0,h);
            for (int year=1;year<=years;year++)
                area.lineTo(w*(year-1)/(years-1),h*year/years);
            area.close();
            p.setColor(0xffbfdbfe);
            c.drawPath(area,p);
            p.setStrokeWidth(dp(2));
            p.setColor(BLUE);
            c.drawLine(0,h/years,w,h,p);
            if (point>=0) {
                float x=point*w;
                c.drawLine(x,0,x,h,p);
                c.drawCircle(x,h*(1+point*(years-1))/years,dp(5),p);
            }
        }
    }

    private static void expression(JSONObject node,SpannableStringBuilder out) throws JSONException {
        switch (node.getString("t")) {
            case "row":
                JSONArray items=node.getJSONArray("items");
                for (int i=0;i<items.length();i++) expression(items.getJSONObject(i),out);
                break;
            case "sup":
                expression(node.getJSONObject("base"),out);
                int start=out.length();
                expression(node.getJSONObject("sup"),out);
                out.setSpan(new SuperscriptSpan(),start,out.length(),Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
                out.setSpan(new RelativeSizeSpan(.7f),start,out.length(),Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
                break;
            default: out.append(node.getString("v"));
        }
    }

    private void visuals(JSONObject data) throws JSONException {
        LinearLayout c=card();
        LinearLayout formula=new LinearLayout(getContext());
        formula.setGravity(Gravity.CENTER);
        formula.setOrientation(HORIZONTAL);
        formula.setTag("formula");
        formula.setContentDescription(data.getString("tex"));
        c.addView(formula,MATCH_PARENT,WRAP_CONTENT);
        JSONArray items=data.getJSONObject("mathAst").getJSONArray("items");
        for (int i=0;i<items.length();i++) {
            JSONObject item=items.getJSONObject(i);
            if (item.getString("t").equals("frac")) {
                LinearLayout fraction=new LinearLayout(getContext());
                fraction.setOrientation(VERTICAL);
                formula.addView(fraction,WRAP_CONTENT,WRAP_CONTENT);
                for (String side:new String[]{"num","den"}) {
                    if (side.equals("den")) {
                        View bar=new View(getContext());
                        bar.setBackgroundColor(INK);
                        fraction.addView(bar,MATCH_PARENT,dp(1));
                    }
                    SpannableStringBuilder s=new SpannableStringBuilder();
                    expression(item.getJSONObject(side),s);
                    math(fraction,s);
                }
            } else math(formula,item.getString("v")+" ");
        }
        JSONObject diagram=data.getJSONObject("diagram");
        HorizontalScrollView scroll=new HorizontalScrollView(getContext());
        scroll.addView(new Pipeline(diagram),dp(diagram.getInt("width")),dp(diagram.getInt("height")));
        c.addView(scroll,MATCH_PARENT,WRAP_CONTENT);
    }

    private void math(LinearLayout box, CharSequence text) {
        TextView t=label(box,null,text,20,INK);
        t.setTypeface(Typeface.SERIF);
        t.setGravity(Gravity.CENTER);
        t.getLayoutParams().width=WRAP_CONTENT;
        ((LayoutParams)t.getLayoutParams()).gravity=Gravity.CENTER;
    }

    private final class Pipeline extends View {
        private final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);
        private final String[] labels;
        private final float[][] nodes,edges;
        private final int contentWidth,contentHeight;
        Pipeline(JSONObject diagram) throws JSONException {
            super(Sdui.this.getContext());
            setTag("pipeline");
            contentWidth=dp(diagram.getInt("width"));
            contentHeight=dp(diagram.getInt("height"));
            JSONArray boxes=diagram.getJSONArray("nodes"), links=diagram.getJSONArray("edges");
            JSONArray texts=diagram.getJSONArray("labels");
            labels=new String[texts.length()];
            for (int i=0;i<labels.length;i++) labels[i]=texts.getJSONObject(i).getString("text");
            nodes=new float[boxes.length()][5];
            for (int i=0;i<nodes.length;i++) {
                JSONObject b=boxes.getJSONObject(i);
                int j=0;
                for (String key:new String[]{"x","y","w","h","r"}) nodes[i][j++]=b.getInt(key);
            }
            edges=new float[links.length()][4];
            for (int i=0;i<edges.length;i++) {
                String[] s=links.getJSONObject(i).getString("d").split(" ");
                for (int j=0;j<4;j++) edges[i][j]=Float.parseFloat(s[j+(j<2?1:2)]);
            }
            setContentDescription(String.join(", ",labels));
            p.setTextAlign(Paint.Align.CENTER);
        }

        @Override protected void onMeasure(int width, int height) {
            setMeasuredDimension(resolveSize(contentWidth,width),resolveSize(contentHeight,height));
        }

        @Override protected void onDraw(Canvas c) {
            float scale=getResources().getDisplayMetrics().density;
            c.save();
            c.scale(scale,scale);
            p.setStrokeWidth(2);
            for (int i=0;i<edges.length;i++) {
                float[] e=edges[i];
                p.setColor(MUTED);
                c.drawLine(e[0],e[1],e[2],e[3],p);
                p.setTextSize(9);
                c.drawText(labels[nodes.length+i],(e[0]+e[2])/2,(e[1]+e[3])/2-5,p);
            }
            for (int i=0;i<nodes.length;i++) {
                float[] n=nodes[i];
                p.setColor(i==0?0xffdbeafe:0xfff1f5f9);
                c.drawRoundRect(n[0],n[1],n[0]+n[2],n[1]+n[3],n[4],n[4],p);
                p.setColor(INK);
                p.setTextSize(13);
                c.drawText(labels[i],n[0]+n[2]/2,n[1]+n[3]/2+4,p);
            }
            c.restore();
        }
    }
}

package dev.exact.c23;

import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.ColorMatrixColorFilter;
import android.graphics.Matrix;
import android.graphics.Paint;
import android.graphics.RadialGradient;
import android.graphics.RectF;
import android.graphics.Shader;
import android.os.SystemClock;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.EditText;
import android.widget.ImageView;
import android.widget.LinearLayout;
import java.nio.charset.StandardCharsets;
import java.util.IdentityHashMap;

import static dev.exact.c23.Native.decode;

/** The Caltrain surfaces draw behind the authored Contract children.
 * C supplies the active station, board, clock and next train progress. */
final class Caltrain {
    private final Main main;
    private final Forma style;
    private final float density;
    private final View[] views;

    Caltrain(Main main,Forma style,View[] views) {
        this.main=main;
        this.style=style;
        this.views=views;
        density=main.getResources().getDisplayMetrics().density;
    }

    View create(int i) {
        String tag=decode(Native.tag(i));
        if ("image".equals(tag)) {
            ImageView image=new ImageView(main);
            byte[] data=Native.asset(i);
            if (data!=null) {
                Bitmap logo=BitmapFactory.decodeByteArray(data,0,data.length);
                image.setImageBitmap(logo);
            }
            image.setScaleType(ImageView.ScaleType.FIT_CENTER);
            image.setAdjustViewBounds(true);
            return image;
        }
        if ("canvas".equals(tag)) {
            switch (style.prop(i,"surface")) {
                case "glass": return new Sky();
                case "map": return new LineMap();
                case "stack": return new Deck();
            }
        }
        if ("header".equals(tag)) return new Column();
        int parent=Native.parent(i);
        if (parent>=0 && "map".equals(style.prop(parent,"surface"))) return new Stops();
        return null;
    }

    void prepare(int i,View view) {
        if (view instanceof Material.RichButton) {
            LinearLayout button=(LinearLayout)view;
            button.setMinimumHeight(0);
            button.setGravity(Gravity.CENTER);
            button.setOrientation(LinearLayout.VERTICAL);
        }
        if (!(view instanceof EditText) && !decode(Native.id(i)).startsWith("dep-")) return;
        View.OnFocusChangeListener previous=view.getOnFocusChangeListener();
        view.setFocusable(true);
        view.setOnFocusChangeListener((v,on) -> {
            if (previous!=null) previous.onFocusChange(v,on);
            if (Native.visible(i)==0) return;
            Native.clock();
            if (Native.trainFocus(i,on?1:0)!=0) main.refreshRows();
        });
        if (view instanceof EditText) view.setOnKeyListener((v,code,event) -> {
            if (event.getAction()!=KeyEvent.ACTION_DOWN) return false;
            String key;
            switch (code) {
                case KeyEvent.KEYCODE_ENTER: key="Enter"; break;
                case KeyEvent.KEYCODE_ESCAPE: key="Escape"; break;
                case KeyEvent.KEYCODE_DEL: key="Backspace"; break;
                case KeyEvent.KEYCODE_DPAD_LEFT: key="ArrowLeft"; break;
                case KeyEvent.KEYCODE_DPAD_RIGHT: key="ArrowRight"; break;
                default:
                    int cp=event.getUnicodeChar();
                    if (cp<32 || !Character.isValidCodePoint(cp)) return false;
                    key=new String(Character.toChars(cp));
            }
            int mask=(event.isShiftPressed()?1:0)|(event.isCtrlPressed()?2:0)
                    |(event.isAltPressed()?4:0)|(event.isMetaPressed()?8:0);
            Native.clock();
            if (Native.shortcut(i,key,mask)!=0) main.refreshRows();
            return false;
        });
    }

    // Sky and Pane are slots. Toggling the artwork or changing to the
    // television layout can move their contents to a different parent.
    private void move(View view,ViewGroup group) {
        if (view.getParent()==group) return;
        ViewGroup.LayoutParams lp=view.getLayoutParams();
        ((ViewGroup)view.getParent()).removeView(view);
        group.addView(view,lp);
    }

    private int em(String length) {
        return Math.round(Forma.number(length.substring(0,length.length()-2))*density*Native.fontSize(0));
    }

    void update(int i,View view) {
        int parent=Native.parent(i);
        if (parent>=0 && views[parent] instanceof Orientation.Scroller) {
            move(view,((Orientation.Scroller)views[parent]).content);
        } else if ("home-screen".equals(view.getTag()) || "stations-screen".equals(view.getTag())) {
            move(view,(ViewGroup)views[parent]);
        }
        ViewGroup.LayoutParams lp=view.getLayoutParams();
        String width=style.prop(i,"width"),height=style.prop(i,"height");
        int w=width.endsWith("em") ? em(width) : lp.width;
        int h=height.endsWith("em") ? em(height) : lp.height;
        if (lp.width!=w || lp.height!=h) {
            lp.width=w; lp.height=h;
            view.setLayoutParams(lp);
        }
        if (view instanceof Sky) ((Sky)view).sync(style.prop(i,"material"),style.prop(i,"station"));
        if (view instanceof LineMap) ((LineMap)view).sync(style.prop(i,"station"),
                Forma.number(style.prop(i,"progress")),Forma.number(style.prop(i,"em")));
        if (view instanceof Deck) ((Deck)view).select(style.prop(i,"focus"));
        if ("deck-screen".equals(view.getTag())) {
            int p=Math.round(20*density);
            view.setPadding(p,p,p,p);
        }
    }

    private class Column extends LinearLayout {
        Column() { super(main); setOrientation(VERTICAL); }
    }

    /** Positions the centers at exactly the same ordinates as the route. */
    private final class Stops extends Column {
        @Override protected void onLayout(boolean changed,int left,int top,int right,int bottom) {
            int n=0;
            for (int j=0;j<getChildCount();j++) if (getChildAt(j).getVisibility()!=GONE) n++;
            int slot=0;
            for (int j=0;j<getChildCount();j++) {
                View row=getChildAt(j);
                if (row.getVisibility()==GONE) continue;
                int height=row.getMeasuredHeight();
                int available=getHeight()-getPaddingTop()-getPaddingBottom()-height;
                int y=getPaddingTop()+Math.round(available*(float)slot++/Math.max(1,n-1));
                row.layout(0,y,getWidth(),y+height);
            }
        }
    }

    final class LineMap extends Column {
        private final Paint paint=new Paint(Paint.ANTI_ALIAS_FLAG);
        String station;
        float progress,em;
        LineMap() { setWillNotDraw(false); }

        void sync(String station,float progress,float em) {
            this.station=station;
            this.progress=progress;
            this.em=em>0 ? em : 16;
            invalidate();
        }

        @Override protected void onDraw(Canvas c) {
            super.onDraw(c);
            if (!(getChildAt(0) instanceof Stops)) return;
            Stops rows=(Stops)getChildAt(0);
            float first=0,last=0,next=-1,selected=-1;
            for (int j=0;j<rows.getChildCount();j++) {
                View row=rows.getChildAt(j);
                if (row.getVisibility()==GONE) continue;
                last=rows.getTop()+row.getTop()+row.getHeight()*.5f;
                if (first==0) first=last;
                if (selected>=0 && next<0) next=last;
                if (("map-"+station).equals(row.getTag())) selected=last;
            }
            float x=getWidth()*.5f,k=em*density/16;
            paint.setColor(0xffbfbfbf);
            c.drawRect(x-1.5f*k,first,x+1.5f*k,last,paint);
            if (selected<0 || progress<0) return;
            if (next<0) next=selected;
            float y=next+progress*(selected-next);
            paint.setColor(0xff2980e6);
            c.drawRect(x-23*k,y-5*k,x-13*k,y+5*k,paint);
        }
    }

    // Elliptical lights from Caltrain's projector. The station selects
    // the horizontal position of the key light.
    private static final class Light {
        final Paint paint=new Paint();
        final Matrix matrix=new Matrix();
        final Shader glow;
        final float x,y,rx,ry,dx,dy,period;
        Light(int color,float x,float y,float rx,float ry,float dx,float dy,int period) {
            this.x=x; this.y=y; this.rx=rx; this.ry=ry; this.dx=dx; this.dy=dy; this.period=period;
            glow=new RadialGradient(0,0,1,color,color&0xffffff,Shader.TileMode.CLAMP);
            paint.setShader(glow);
        }

        void draw(Canvas c,int width,int height,double seconds) {
            double angle=seconds*2*Math.PI/period;
            matrix.setScale(rx*width,ry*height);
            matrix.postTranslate(width*(x+dx*(float)Math.sin(angle)),height*(y+dy*(float)Math.cos(angle)));
            glow.setLocalMatrix(matrix);
            c.drawRect(0,0,width,height,paint);
        }
    }

    final class Sky extends Column {
        private final Paint phosphor=new Paint(),scanline=new Paint();
        private Light[] lights=new Light[0];
        private int base;
        String material="",station="";
        Sky() {
            setWillNotDraw(false);
            // Map dark ink to phosphor and light paper to the CRT ground.
            float[] m=new float[20];
            int[] low={138,255,177}, high={3,24,21};
            for (int i=0;i<3;i++) {
                float amount=(high[i]-low[i])/255f;
                m[i*5]=amount*.2126f;
                m[i*5+1]=amount*.7152f;
                m[i*5+2]=amount*.0722f;
                m[i*5+4]=low[i];
            }
            m[18]=1;
            phosphor.setColorFilter(new ColorMatrixColorFilter(m));
            scanline.setColor(0x2c001810);
        }

        void sync(String mode,String stop) {
            if (material.equals(mode) && station.equals(stop)) return;
            material=mode;
            station=stop;
            int hash=7;
            for (byte b:stop.getBytes(StandardCharsets.UTF_8)) hash=hash*31+(b&255);
            float x=Integer.remainderUnsigned(hash,23)/22f;
            switch (mode) {
                case "ink":
                    base=0xfff4e7ce;
                    lights=new Light[]{
                        new Light(0xfffffbf1,x,.38f,1.1f,.76f,0,0,1),
                        new Light(0x54c7a568,.7f,.99f,.8f,.56f,0,0,1)};
                    break;
                case "crt":
                    base=0xff031816;
                    lights=new Light[]{new Light(0x4a1cb774,.5f,.4f,.9f,.04f,0,.6f,7)};
                    break;
                default:
                    base=0xff060e2a;
                    lights=new Light[]{
                        new Light(0xcc0b497a,.26f,.6f,.93f,.75f,.08f,.06f,17),
                        new Light(0xbb3834b9,.95f,.37f,.77f,.65f,-.11f,.12f,12),
                        new Light(0x6e03b6b6,.12f+x*.6f,.27f,.55f,.21f,.24f,.17f,8),
                        new Light(0x739185ff,.5f,.96f,.9f,.29f,-.22f,.13f,11),
                        new Light(0x7a4edab1,.97f,.74f,.55f,.21f,-.11f,.14f,9)};
            }
            invalidate();
        }

        @Override protected void onDraw(Canvas c) {
            super.onDraw(c);
            c.drawColor(base);
            double seconds=SystemClock.uptimeMillis()/1000.;
            for (Light light:lights) light.draw(c,getWidth(),getHeight(),seconds);
            if (!"ink".equals(material) && android.animation.ValueAnimator.areAnimatorsEnabled())
                postInvalidateOnAnimation();
        }

        @Override protected void dispatchDraw(Canvas c) {
            if (!"crt".equals(material)) { super.dispatchDraw(c); return; }
            int layer=c.saveLayer(0,0,getWidth(),getHeight(),phosphor);
            super.dispatchDraw(c);
            c.restoreToCount(layer);
            for (float y=0;y<getHeight();y+=3*density) c.drawRect(0,y,getWidth(),y+density,scanline);
        }
    }

    /** Fanned cards, with the same spring and perspective model as projector/src/stack.rs. */
    final class Deck extends Column {
        private final IdentityHashMap<View,Pose> poses=new IdentityHashMap<>();
        private long tick;
        private boolean running;
        String focus="";

        void select(String id) {
            if (id.equals(focus)) return;
            focus=id;
            requestLayout();
        }

        @Override protected void onMeasure(int w,int h) {
            int width=MeasureSpec.getSize(w);
            for (int j=0;j<getChildCount();j++) {
                View card=getChildAt(j);
                if (card.getVisibility()==GONE) continue;
                card.measure(MeasureSpec.makeMeasureSpec(width,MeasureSpec.EXACTLY),
                        MeasureSpec.makeMeasureSpec(0,MeasureSpec.UNSPECIFIED));
            }
            setMeasuredDimension(width,MeasureSpec.getSize(h));
        }

        @Override protected void onLayout(boolean changed,int left,int top,int right,int bottom) {
            int slot=0;
            for (int j=0;j<getChildCount();j++) {
                View card=getChildAt(j);
                if (card.getVisibility()==GONE) continue;
                int height=card.getMeasuredHeight();
                card.layout(0,0,getWidth(),height);
                boolean hot=("card-"+focus).equals(card.getTag());
                Pose p=poses.get(card);
                if (p==null) {
                    p=new Pose(slot);
                    poses.put(card,p);
                }
                p.target(slot++,height/density,hot,!focus.isEmpty());
            }
            running=true;
            tick=SystemClock.uptimeMillis();
            animateFrame();
        }

        private void animateFrame() {
            long now=SystemClock.uptimeMillis();
            float dt=Math.min(2,(now-tick)*.001f);
            tick=now;
            running=false;
            for (int j=0;j<getChildCount();j++) {
                View card=getChildAt(j);
                Pose p=poses.get(card);
                if (card.getVisibility()==GONE || p==null) continue;
                running|=p.advance(dt);
                p.place(card,getWidth(),getHeight());
            }
            if (running) postInvalidateOnAnimation();
        }

        @Override protected void dispatchDraw(Canvas c) {
            if (running) animateFrame();
            super.dispatchDraw(c);
        }
    }

    private final class Pose {
        final float[] value=new float[5],speed=new float[5],goal=new float[5],m=new float[9];
        final Matrix transform=new Matrix();
        final RectF bounds=new RectF();

        Pose(int index) {
            int n=Math.min(index,5);
            value[0]=12*n;
            value[1]=-46*n;
            value[3]=1;
            value[4]=index<6 ? 1 : 0;
        }

        void target(int index,float height,boolean hot,boolean selected) {
            goal[0]=8+(6-index)*Math.max(height,1)*.56f;
            goal[1]=index>=7 ? -400 : -34*index+(hot?120:0);
            goal[2]=hot?0:-.3f;
            goal[3]=hot?1.04f:1;
            goal[4]=index>=7 ? 0 : selected&&!hot?.82f:1;
        }

        boolean advance(float dt) {
            boolean changed=false;
            if (android.animation.ValueAnimator.areAnimatorsEnabled()) {
                while (dt>0) {
                    float h=Math.min(dt,1/120f);
                    for (int i=0;i<5;i++) {
                        speed[i]+=h*(170*(goal[i]-value[i])-26.07681f*speed[i]);
                        value[i]+=h*speed[i];
                    }
                    dt-=h;
                }
                for (int i=0;i<5;i++) if (Math.abs(value[i]-goal[i])+Math.abs(speed[i])>.001f)
                    changed=true;
            }
            if (!changed) {
                System.arraycopy(goal,0,value,0,5);
                java.util.Arrays.fill(speed,0);
            }
            return changed;
        }

        void place(View card,int width,int height) {
            float cx=width*.5f,cy=height*.5f,h=card.getHeight()*.5f;
            float scale=value[3],dy=(float)Math.cos(value[2])*scale,dz=(float)Math.sin(value[2])*scale;
            float z=value[1]*density-dz*h,focal=900*density;
            m[0]=scale; m[1]=-cx*dz/focal; m[2]=(1-scale)*cx-cx*z/focal;
            m[3]=0; m[4]=dy-cy*dz/focal; m[5]=value[0]*density+h-dy*h-cy*z/focal;
            m[6]=0; m[7]=-dz/focal; m[8]=1-z/focal;
            transform.setValues(m);
            bounds.set(0,0,width,card.getHeight());
            transform.mapRect(bounds);
            float margin=4*density;
            float k=Math.max(0,Math.min(1,Math.min((width-2*margin)/bounds.width(),
                    (height-2*margin)/bounds.height())));
            float dx=fit(width,bounds.left,bounds.right,k,margin);
            float offset=fit(height,bounds.top,bounds.bottom,k,margin);
            transform.postScale(k,k);
            transform.postTranslate(dx,offset);
            card.setAnimationMatrix(transform);
            card.setTranslationZ(value[1]*density);
            card.setAlpha(Math.max(0,Math.min(1,value[4])));
        }

        private float fit(float size,float lo,float hi,float k,float margin) {
            return Math.max(margin-lo*k,Math.min((1-k)*size/2,size-margin-hi*k));
        }
    }
}

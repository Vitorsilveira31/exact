package dev.exact.c23;

import android.app.Notification;
import android.app.NotificationManager;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.os.SystemClock;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.EditText;
import android.widget.ImageView;
import android.widget.TextView;
import java.time.Duration;
import org.robolectric.shadow.api.Shadow;
import org.robolectric.shadows.ShadowActivity;
import org.robolectric.shadows.ShadowSystemClock;

import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

final class CaltrainFixture {
    private static void arrange(View root) {
        resize(root,410,860);
        frames(2);
        resize(root,410,860);
    }

    private static View first(View view,String prefix) {
        if (view.getVisibility()!=View.VISIBLE) return null;
        if (String.valueOf(view.getTag()).startsWith(prefix)) return view;
        if (view instanceof ViewGroup) {
            ViewGroup group=(ViewGroup)view;
            for (int i=0;i<group.getChildCount();i++) {
                View child=first(group.getChildAt(i),prefix);
                if (child!=null) return child;
            }
        }
        return null;
    }

    private static void hover(View view,int action) {
        long t=SystemClock.uptimeMillis();
        MotionEvent event=MotionEvent.obtain(t,t,action,1,1,0);
        event.setSource(InputDevice.SOURCE_MOUSE);
        view.dispatchGenericMotionEvent(event);
        event.recycle();
    }

    private static int sky(View root,String material) {
        Caltrain.Sky sky=root.findViewWithTag("sky");
        assertEquals(material,sky.material);
        assertTrue(sky.getWidth()>0 && sky.getHeight()>0);
        Bitmap image=Bitmap.createBitmap(sky.getWidth(),sky.getHeight(),Bitmap.Config.ARGB_8888);
        sky.onDraw(new Canvas(image));
        int color=image.getPixel(image.getWidth()/2,image.getHeight()/2);
        image.recycle();
        return color;
    }

    static void exercise(Main main,View root) {
        arrange(root);
        assertNotNull(root.findViewWithTag("caltrain-main"));
        assertEquals("Mountain View",label(root,"station-name"));
        assertEquals("28",label(root,"countdown-mv-north-131"));
        assertNotNull(root.findViewWithTag("home-screen"));
        TextView headline=root.findViewWithTag("aurora-title");
        assertTrue(android.graphics.Color.alpha(headline.getCurrentTextColor())>0);
        ImageView logo=root.findViewWithTag("logo");
        assertNotNull(logo.getDrawable());
        assertEquals(dp(root,96),logo.getWidth());
        assertEquals(dp(root,36),logo.getHeight());
        assertEquals("Mountain View",label(root,"map-name-mv"));
        Caltrain.LineMap map=root.findViewWithTag("line-map");
        assertEquals("mv",map.station);
        View sf=root.findViewWithTag("map-sf"),sj=root.findViewWithTag("map-sj");
        assertEquals(dp(root,16),sf.getTop());
        assertEquals(map.getHeight()-dp(root,16),sj.getBottom());
        Bitmap drawn=render(map);
        int train=0;
        for (int y=0;y<drawn.getHeight();y++) if (drawn.getPixel(drawn.getWidth()/2-dp(root,18),y)==0xff2980e6)
            train++;
        assertTrue("next train",train>=dp(root,8));
        drawn.recycle();
        int glass=sky(root,"glass");
        tap(root,"material-ink");
        int paper=sky(root,"ink");
        assertNotEquals(glass,paper);
        tap(root,"material-crt");
        assertNotEquals(paper,sky(root,"crt"));
        tap(root,"material-glass");
        tap(root,"scheme-dark");
        tap(root,"scheme-light");
        TextView countdown=(TextView)first(root,"countdown-");
        assertNotNull(countdown);
        String before=countdown.getText().toString();
        ShadowSystemClock.advanceBy(Duration.ofSeconds(60));
        frames(2);
        assertNotEquals(before,countdown.getText().toString());
        tap(root,"deck-toggle");
        arrange(root);
        Caltrain.Deck deck=root.findViewWithTag("deck");
        assertEquals(dp(root,460),deck.getHeight());
        View card=first(deck,"card-");
        assertNotNull(card);
        assertTrue(card.getHeight()>0 && card.getWidth()>0);
        assertTrue(card.performClick());
        arrange(root);
        assertEquals("card-"+deck.focus,card.getTag());
        ShadowSystemClock.advanceBy(Duration.ofMillis(850));
        render(deck).recycle();
        assertTrue(card.getTranslationZ()>0);
        tap(root,"deck-toggle");
        tap(root,"change-station");
        arrange(root);
        assertNotNull(root.findViewWithTag("stations-screen"));
        EditText search=root.findViewWithTag("station-search");
        assertTrue(search.requestFocus());
        search.dispatchKeyEvent(new KeyEvent(KeyEvent.ACTION_DOWN,KeyEvent.KEYCODE_P));
        assertTrue(label(root,"search-hint").endsWith("p"));
        search.setText("Palo");
        assertNull(root.findViewWithTag("station-mv"));
        View station=root.findViewWithTag("station-paloalto");
        assertNotNull(station);
        hover(station,MotionEvent.ACTION_HOVER_ENTER);
        assertNotNull(root.findViewWithTag("station-hot-paloalto"));
        hover(station,MotionEvent.ACTION_HOVER_EXIT);
        assertNull(root.findViewWithTag("station-hot-paloalto"));
        tap(root,"station-paloalto");
        arrange(root);
        assertEquals("Palo Alto",label(root,"station-name"));
        assertEquals("paloalto",map.station);
        tap(root,"sky-toggle");
        arrange(root);
        assertNull(root.findViewWithTag("sky"));
        assertEquals("Palo Alto",label(root,"station-name"));
        assertTrue(root.findViewWithTag("station-name").isShown());
        tap(root,"open-deck");
        arrange(root);
        tap(root,"deck-card");
        assertEquals("deck-tapped",label(root,"deck-message"));
        tap(root,"deck-back");
        notifications(main,root);
        tap(root,"change-station");
        assertEquals("",label(root,"station-search"));
        ShadowActivity host=Shadow.extract(main);
        assertNull(host.getNextStartedActivity());
    }

    private static Notification find(NotificationManager manager) {
        for (var n:manager.getActiveNotifications())
            if (n.getId()==Activities.ID) return n.getNotification();
        return null;
    }

    private static void notifications(Main main,View root) {
        ShadowActivity host=Shadow.extract(main);
        NotificationManager manager=main.getSystemService(NotificationManager.class);
        assertNull(host.getLastRequestedPermission());
        tap(root,"start-activity");
        var ask=host.getLastRequestedPermission();
        String permission=android.Manifest.permission.POST_NOTIFICATIONS;
        assertArrayEquals(new String[]{permission},ask.requestedPermissions);
        assertEquals("android.content.pm.action.REQUEST_PERMISSIONS",host.getNextStartedActivity().getAction());
        host.grantPermissions(permission);
        main.onRequestPermissionsResult(Activities.REQUEST,ask.requestedPermissions,
                new int[]{android.content.pm.PackageManager.PERMISSION_GRANTED});
        frames(4);
        Notification train=find(manager);
        assertNotNull(train);
        assertEquals("Palo Alto",train.extras.getString(Notification.EXTRA_TITLE));
        assertEquals("On time",train.extras.getString(Notification.EXTRA_TEXT));
        tap(root,"delay-train");
        frames(4);
        assertEquals("Delayed by 10 minutes",find(manager).extras.getString(Notification.EXTRA_TEXT));
        tap(root,"end-activity");
        frames(4);
        assertNull(find(manager));
    }
}

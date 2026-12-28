package dev.exact.c23;

import android.app.Dialog;
import android.graphics.Bitmap;
import android.graphics.Color;
import android.graphics.Canvas;
import android.graphics.drawable.AnimatedImageDrawable;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;
import android.location.Location;
import android.location.LocationManager;
import android.location.LocationRequest;
import android.net.Uri;
import android.os.SystemClock;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.inputmethod.EditorInfo;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.ImageView;
import android.widget.ProgressBar;
import android.widget.RadioButton;
import android.widget.RadioGroup;
import android.widget.ScrollView;
import android.widget.Spinner;
import android.widget.TextView;

import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.RuntimeEnvironment;
import org.robolectric.android.controller.ActivityController;
import org.robolectric.annotation.Config;
import org.robolectric.shadow.api.Shadow;
import org.robolectric.shadows.ShadowActivity;
import org.robolectric.shadows.ShadowChoreographer;
import org.robolectric.shadows.ShadowDialog;
import org.robolectric.shadows.ShadowLocationManager;
import org.robolectric.shadows.ShadowLog;
import org.robolectric.shadows.ShadowLooper;
import org.robolectric.shadows.ShadowPaint;

import java.io.ByteArrayInputStream;
import java.io.IOException;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.util.concurrent.BlockingQueue;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.LinkedBlockingQueue;
import java.util.concurrent.TimeUnit;

import static android.Manifest.permission.ACCESS_COARSE_LOCATION;
import static android.Manifest.permission.ACCESS_FINE_LOCATION;
import static android.content.pm.ActivityInfo.*;
import static android.content.pm.PackageManager.PERMISSION_DENIED;
import static android.content.pm.PackageManager.PERMISSION_GRANTED;
import static android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON;
import static org.junit.Assert.*;

@RunWith(RobolectricTestRunner.class)
@Config(manifest = Config.NONE, sdk = 35)
public final class Widgets {
    @Test public void originalContract() throws Exception {
        String contract = System.getProperty("contract");
        if (contract.equals("theme-fixture") || contract.equals("forma-host") ||
                contract.equals("module-fixture") || contract.equals("sparkline") || contract.equals("apple-vectors")) {
            // Start a second Activity under the other OS scheme. The C
            // document keeps its state, as it does after a configuration change.
            RuntimeEnvironment.setQualifiers("+notnight");
            exercise(contract, false);
            RuntimeEnvironment.setQualifiers("+night");
            exercise(contract, true);
        } else exercise(contract, false);
    }

    private void exercise(String contract, boolean night) throws Exception {
        if (contract.equals("motion-gallery") || contract.equals("update-lab")
                || contract.equals("variable-type") || contract.equals("video-player")
                || contract.equals("stream-fixture") || contract.equals("textflow")
                || contract.equals("shared-elements") || contract.equals("completion-storm")
                || contract.equals("messages-stress") || contract.equals("reflow")
                || contract.equals("apple-list") || contract.equals("studio") || contract.equals("apple-gestures")
                || contract.equals("frame") || contract.equals("navigation-forms") || contract.equals("sentry")
                || contract.equals("form-check") || contract.equals("reading-room") || contract.equals("live-video")
                || contract.equals("surface-terminal") || contract.equals("web-fixture")
                || contract.equals("local-chat") || contract.equals("chat") || contract.equals("player")
                || contract.equals("fieldbook") || contract.equals("files") || contract.equals("sheet")
                || contract.equals("shop") || contract.equals("caltrain") || contract.equals("duo-lab")) {
            ShadowChoreographer.setPaused(true);
            ShadowChoreographer.setFrameDelay(java.time.Duration.ofMillis(16));
        }
        var activity = Robolectric.buildActivity(Main.class);
        SheetFixture sheet=contract.equals("sheet") ? new SheetFixture() : null;
        if (sheet!=null) activity.get().calculator=sheet;
        Video video = contract.equals("video-player") || contract.equals("shared-elements") ? new Video() : null;
        if (video != null) activity.get().media = video;
        StreamFixture stream = contract.equals("stream-fixture") ? new StreamFixture() : null;
        if (stream != null) activity.get().sockets = stream;
        FenceFixture fences = contract.equals("geofence-fixture") ? new FenceFixture() : null;
        if (fences != null) activity.get().regions = fences;
        StormFixture storm = contract.equals("completion-storm") ? new StormFixture() : null;
        if (storm != null) activity.get().sockets = storm;
        ImagesFixture photos = contract.equals("apple-images") ? new ImagesFixture() : null;
        if (photos != null) activity.get().sockets = photos;
        StudioFixture studio = contract.equals("studio") ? new StudioFixture() : null;
        if (studio != null) activity.get().sockets = studio;
        FormsFixture forms = contract.equals("navigation-forms") ? new FormsFixture() : null;
        if (forms != null) activity.get().sockets = forms;
        SentryFixture sentry = contract.equals("sentry") ? new SentryFixture() : null;
        if (sentry != null) activity.get().sockets = sentry;
        ViewerFixture viewer = contract.equals("live-video") ? new ViewerFixture() : null;
        if (viewer != null) activity.get().sockets = viewer;
        PeopleFixture people = contract.equals("contacts-calendar-fixture") ? new PeopleFixture() : null;
        if (people != null) activity.get().store = people;
        MapFixture map = contract.equals("map-demo") ? new MapFixture() : null;
        if (map != null) activity.get().tiles = map;
        LiveFixture live = contract.equals("large-live-list") ? new LiveFixture() : null;
        if (live != null) activity.get().sockets = live;
        LocalChatFixture local = contract.equals("local-chat") ? new LocalChatFixture() : null;
        if (local != null) activity.get().sockets = local;
        PlaylistFixture playlist = contract.equals("player") ? new PlaylistFixture() : null;
        if (playlist != null) {
            activity.get().tracks = playlist;
            activity.get().media = playlist;
        }
        BlockingQueue<Reply> requests = new LinkedBlockingQueue<>();
        activity.get().connections = url -> new Reply(url, requests);
        activity.setup();
        try {
            ViewGroup content = activity.get().findViewById(android.R.id.content);
            ScrollView scroll = (ScrollView) content.getChildAt(0);
            View root = scroll.getChildAt(0);
            switch (contract) {
                case "forma-starter":
                    ModernFixture.starter(root);
                    break;
                case "apple-text":
                    ModernFixture.text(root);
                    break;
                case "apple-vectors":
                    ModernFixture.vectors(root, night);
                    break;
                case "apple-tabs":
                    ModernFixture.tabs(activity.get(), root, requests);
                    break;
                case "product-tabs":
                    ModernFixture.product(root);
                    break;
                case "apple-alerts":
                    AdditionsFixture.alerts(root);
                    break;
                case "process-identity":
                    ImagesFixture.identity(root, requests);
                    break;
                case "apple-images":
                    photos.exercise(root, requests);
                    break;
                case "surface-meter":
                    MeterFixture.exercise(root);
                    break;
                case "apple-list":
                    PagedFixture.exercise(root, requests);
                    break;
                case "apple-navigation":
                    NavigationFixture.exercise(activity.get(), root);
                    break;
                case "surface-terminal":
                    TerminalFixture.exercise(root);
                    break;
                case "web-fixture":
                    WebFixture.exercise(activity.get(), root);
                    break;
                case "notes":
                    NotesFixture.exercise(activity.get(), root, requests);
                    break;
                case "local-chat":
                    local.exercise(activity.get(), root, requests);
                    break;
                case "chat":
                    ChatHistoryFixture.exercise(activity.get(), root);
                    break;
                case "player":
                    playlist.exercise(activity.get(), root);
                    break;
                case "sdui-demo":
                    SduiFixture.exercise(root);
                    break;
                case "fieldbook":
                    FieldbookFixture.exercise(activity.get(),root);
                    break;
                case "files":
                    FileBrowserFixture.exercise(activity.get(),root);
                    break;
                case "sheet":
                    sheet.exercise(activity.get(),root);
                    break;
                case "shop":
                    ShopFixture.exercise(activity.get(),root);
                    assertTrue(requests.isEmpty());
                    break;
                case "caltrain":
                    CaltrainFixture.exercise(activity.get(),root);
                    assertTrue(requests.isEmpty());
                    break;
                case "duo-lab":
                    DuoFixture.exercise(activity.get(),root);
                    assertTrue(requests.isEmpty());
                    break;
                case "live-video":
                    viewer.exercise(root, requests);
                    break;
                case "form-check":
                case "reading-room":
                    PanesFixture.exercise(activity.get(), root, contract);
                    break;
                case "sentry":
                    sentry.exercise(root, requests);
                    break;
                case "koma":
                    KomaFixture.exercise(activity, root);
                    break;
                case "navigation-forms":
                    forms.exercise(activity.get(), root, requests);
                    break;
                case "frame":
                    FrameFixture.exercise(activity, root);
                    break;
                case "badge":
                    BadgeFixture.exercise(activity.get(), root);
                    break;
                case "stocktake":
                    StockFixture.exercise(activity.get(), root);
                    break;
                case "apple-gestures":
                    GesturesFixture.exercise(root);
                    break;
                case "studio":
                    studio.exercise(root, requests);
                    break;
                case "apple-appearance":
                    AdditionsFixture.appearance(root);
                    break;
                case "apple-fields":
                    AdditionsFixture.fields(root);
                    break;
                case "tier2-text":
                    AdditionsFixture.tier2(root);
                    break;
                case "reflow":
                    ReflowFixture.exercise(root);
                    break;
                case "canvas-gallery":
                    CanvasFixture.exercise(root);
                    break;
                case "shared-elements":
                    SharedFixture.exercise(root, video);
                    break;
                case "typetour":
                    TourFixture.exercise(root);
                    break;
                case "large-live-list":
                    live.exercise(activity.get(), root);
                    break;
                case "messages-stress":
                    HistoryFixture.exercise(root);
                    break;
                case "unsaid":
                    Unsaid.exercise(activity.get(), root);
                    break;
                case "map-demo":
                    map.exercise(root);
                    break;
                case "contacts-calendar-fixture":
                    people.exercise(activity, root);
                    break;
                case "completion-storm":
                    storm.exercise(root);
                    break;
                case "activity-fixture":
                    ActivityFixture.exercise(activity, root);
                    break;
                case "geofence-fixture":
                    fences.exercise(activity, root);
                    break;
                case "textflow":
                    Flow.exercise(root);
                    break;
                case "stream-fixture":
                    stream.exercise(root);
                    break;
                case "carousel":
                    Carousel.exercise(root);
                    break;
                case "video-player":
                    video.exercise(activity, root);
                    break;
                case "variable-type":
                    variableType(root);
                    break;
                case "update-lab":
                    updateLab(activity, root);
                    break;
                case "svg-gallery":
                    svgGallery(root);
                    break;
                case "motion-gallery":
                    motion(root);
                    break;
                case "sparkline":
                    sparkline(root, night);
                    break;
                case "module-fixture":
                    if (night) moduleDenied(activity.get(), root);
                    else moduleFixture(activity, root);
                    break;
                case "listen-fixture":
                    listenFixture(root);
                    break;
                case "orientation-fixture":
                    orientation(activity.get(), root);
                    break;
                case "theme-fixture":
                    themeFixture(root, night);
                    break;
                case "forma-host":
                    formaHost(root, night);
                    break;
                case "hello":
                    assertEquals("Hello world", ((TextView) root).getText().toString());
                    break;
                case "counter":
                    counter(root);
                    break;
                case "input-change":
                    input(root);
                    break;
                case "testid-dynamic":
                    dynamicIds(root);
                    break;
                case "when-else":
                    visibility(root);
                    break;
                case "select-walk-fixture":
                    selectWalk(root);
                    break;
                case "windows-desk":
                    windowsDesk(root);
                    break;
                case "weather-now":
                    weather(activity.get(), root, requests);
                    break;
                case "material-specimens":
                    TextView intro = (TextView) ((ViewGroup) root).getChildAt(0);
                    assertEquals("Launch with x_plan naming a specimen's plan.", intro.getText());
                    break;
                case "navigation-bar":
                    navigation(root);
                    break;
                case "top-app-bar":
                case "top-app-bar-up":
                    topBar(activity.get(), root, contract.endsWith("-up"));
                    break;
                case "checkbox-checked":
                case "checkbox-unchecked":
                    CheckBox mark = root.findViewWithTag("specimen");
                    assertEquals(contract.equals("checkbox-checked"), mark.isChecked());
                    assertEquals("Done", mark.getContentDescription());
                    assertEquals(ViewGroup.LayoutParams.WRAP_CONTENT, mark.getLayoutParams().width);
                    break;
                case "text-field-disabled":
                case "text-field-empty":
                case "text-field-filled":
                case "text-field-focused":
                    field(root, contract);
                    break;
                case "filled-button":
                case "filled-button-disabled":
                case "outlined-button":
                case "text-button":
                case "tonal-button":
                case "tonal-button-disabled":
                    button(root.findViewWithTag("specimen"), contract);
                    break;
                case "radio-selected":
                case "radio-unselected":
                    RadioButton radio = root.findViewWithTag("specimen");
                    assertEquals(contract.equals("radio-selected"), radio.isChecked());
                    assertEquals("Choice", radio.getContentDescription());
                    break;
                case "segmented-buttons":
                    segments(root.findViewWithTag("specimen"));
                    break;
                case "icon-button":
                case "icon-button-outlined":
                case "icon-button-tonal":
                case "icon-toggle-checked":
                case "filled-button-icon":
                case "text-button-icon":
                    icon(root.findViewWithTag("specimen"), contract);
                    break;
                default:
                    fail("Unknown Contract");
            }
        } finally {
            activity.pause().stop().destroy();
        }
    }

    static void resize(View view, int width, int height) {
        int w = dp(view, width), h = dp(view, height);
        for (int pass = 0; pass < 2; pass++) {
            view.measure(View.MeasureSpec.makeMeasureSpec(w, View.MeasureSpec.EXACTLY),
                    View.MeasureSpec.makeMeasureSpec(h, View.MeasureSpec.EXACTLY));
            view.layout(0, 0, w, h);
        }
    }

    static void touch(View view, int action, int x, int y) {
        long time = SystemClock.uptimeMillis();
        MotionEvent e = MotionEvent.obtain(time, time, action, dp(view, x), dp(view, y), 0);
        assertTrue(view.dispatchTouchEvent(e));
        e.recycle();
    }

    private static void variableType(View root) {
        View page = (View) root.getParent();
        resize(page, 390, 844);
        assertEquals(1, Native.faceCount());
        assertEquals("Roboto Flex", Native.decode(Native.faceName(0)));
        assertTrue(Native.faceData(0).length > 32000);
        View pad = root.findViewWithTag("pad"), handle = root.findViewWithTag("handle");
        View poster = root.findViewWithTag("poster");
        assertEquals(dp(root, 10), root.getPaddingLeft());
        assertEquals(0xff2002f5, ground(poster));
        assertEquals(dp(root, 164), pad.getWidth());
        assertEquals(dp(root, 140), pad.getHeight());
        assertEquals(dp(root, 46), handle.getWidth());
        assertEquals(dp(root, 16), poster.getWidth() - pad.getRight());
        assertEquals(dp(root, 16), poster.getHeight() - pad.getBottom());
        assertEquals(dp(root, 58), handle.getTranslationX(), 1f);
        assertEquals(0x18cecbdf, ground(handle));
        assertEquals("Width 100%, weight 918", pad.getStateDescription());
        VariableType.Row row = root.findViewWithTag("row-0");
        assertNotNull(root.findViewWithTag("row-12"));
        assertNotSame(android.graphics.Typeface.DEFAULT, row.paint.getTypeface());
        Bitmap frame = render(row);
        boolean ink = false;
        for (int y = 0; y < frame.getHeight() && !ink; y++) for (int x = 0; x < frame.getWidth(); x++)
            if (frame.getPixel(x, y) == 0xfff2f1f3) { ink = true; break; }
        assertTrue(ink);
        float start = row.slide;
        frames(22);
        render(row);
        assertTrue("Rows slide left", row.slide < start);
        touch(pad, MotionEvent.ACTION_DOWN, 23, 23);
        assertEquals("Width 50%, weight 1000", pad.getStateDescription());
        assertEquals(0, handle.getTranslationX(), .1f);
        render(row);
        assertTrue(row.paint.getFontVariationSettings().contains("'wdth' 50"));
        touch(pad, MotionEvent.ACTION_MOVE, 160, 150);
        assertEquals("Width 150%, weight 100", pad.getStateDescription());
        assertEquals(dp(root, 116), handle.getTranslationX(), .1f);
        assertEquals(dp(root, 92), handle.getTranslationY(), .1f);
        touch(pad, MotionEvent.ACTION_CANCEL, 160, 150);
        assertTrue(pad.dispatchKeyEvent(new KeyEvent(KeyEvent.ACTION_DOWN, KeyEvent.KEYCODE_MOVE_HOME)));
        assertTrue(pad.dispatchKeyEvent(new KeyEvent(0, 0, KeyEvent.ACTION_DOWN, KeyEvent.KEYCODE_DPAD_LEFT, 0,
                KeyEvent.META_SHIFT_ON)));
        assertEquals("Width 90%, weight 944", pad.getStateDescription());
        View posterText = (View) row.getParent();
        touch(posterText, MotionEvent.ACTION_DOWN, 13, 5);
        assertEquals("Width 90%, weight 1000", pad.getStateDescription());
        frames(24);
        render(row);
        assertTrue(row.paint.getFontVariationSettings().contains("'slnt' -10"));
        touch(posterText, MotionEvent.ACTION_UP, 13, 5);
        assertEquals("Width 90%, weight 944", pad.getStateDescription());
        resize(page, 1024, 768);
        assertEquals(dp(root, 24), root.getPaddingLeft());
        assertNull(root.findViewWithTag("row-12"));
    }

    static String label(View root, String tag) {
        TextView text = root.findViewWithTag(tag);
        assertNotNull(tag, text);
        return text.getText().toString();
    }

    private static void updateLab(ActivityController<Main> activity, View root) {
        layout(root);
        assertEquals(1, Native.timerCount());
        assertEquals(250, Native.timerDelay(0));
        assertEquals("Contract v26", label(root, "contract-version"));
        assertEquals("Not run yet", label(root, "ts-version"));
        assertEquals("Executor: waiting", label(root, "rust-executor"));
        assertEquals("Baked through Rust: Rust v13 × 2", label(root, "rust-constants"));
        assertEquals(0xfff3f5f9, ground(root));
        TextView version = root.findViewWithTag("contract-version");
        assertEquals(0xff233d62, ground((View) version.getParent()));
        assertEquals(0xffffffff, version.getCurrentTextColor());
        EditText note = root.findViewWithTag("note");
        assertEquals(dp(root, 12), note.getPaddingLeft());
        assertEquals(0xff23304a, note.getCurrentTextColor());
        assertEquals("Keep this note through a reload", note.getText().toString());
        note.setText("Não apagar");
        tap(root, "increment");
        assertEquals("Counter: 2", label(root, "counter"));
        tap(root, "toggle-live");
        frames(21);
        assertEquals("Live probes paused", label(root, "live-status"));
        assertEquals("Not run yet", label(root, "rust-version"));
        tap(root, "run-ts");
        assertEquals("TS v13", label(root, "ts-version"));
        assertEquals("2 → 8", label(root, "ts-result"));
        assertNull(root.findViewWithTag("rust-result"));
        tap(root, "run-rust");
        assertEquals("Rust v13", label(root, "rust-version"));
        assertEquals("2 → 4", label(root, "rust-result"));
        assertEquals("Executor: Native", label(root, "rust-executor"));
        tap(root, "increment");
        frames(20);
        assertEquals("2 → 4", label(root, "rust-result"));
        tap(root, "toggle-live");
        assertNull(root.findViewWithTag("run-rust"));
        frames(20);
        assertEquals("3 → 12", label(root, "ts-result"));
        assertEquals("3 → 6", label(root, "rust-result"));
        assertEquals("Não apagar", note.getText().toString());
        tap(root, "reset");
        assertEquals("Keep this note through a reload", note.getText().toString());
        activity.pause();
        frames(20);
        assertEquals("3 → 6", label(root, "rust-result"));
        activity.resume();
        frames(20);
        assertEquals("1 → 2", label(root, "rust-result"));
        assertEquals("1 → 4", label(root, "ts-result"));
    }

    static Bitmap render(View view) {
        assertTrue(String.valueOf(view.getTag()), view.getWidth() > 0 && view.getHeight() > 0);
        Bitmap bitmap = Bitmap.createBitmap(view.getWidth(), view.getHeight(), Bitmap.Config.ARGB_8888);
        view.draw(new Canvas(bitmap));
        return bitmap;
    }

    private static int pixel(View view, int x, int y) {
        return render(view).getPixel(dp(view, x), dp(view, y));
    }

    private static void svgTap(View root, String tag, int x, int y, String expected) {
        Svg view = root.findViewWithTag("fx-" + tag);
        long time = SystemClock.uptimeMillis();
        for (int action : new int[]{MotionEvent.ACTION_DOWN, MotionEvent.ACTION_UP}) {
            MotionEvent e = MotionEvent.obtain(time, time, action, dp(root, x), dp(root, y), 0);
            assertTrue(view.dispatchTouchEvent(e));
            e.recycle();
        }
        assertEquals(expected, ((TextView) root.findViewWithTag("picked-label")).getText());
    }

    private static void svgGallery(View root) {
        int[] counts = {9,3,9,8,3,3,2,5,14,2};
        ViewGroup tiles = (ViewGroup) ((ViewGroup) root).getChildAt(1);
        java.util.ArrayList<String> empty = new java.util.ArrayList<>();
        for (int stage = 1; stage <= counts.length; stage++) {
            tap(root, "page-" + stage);
            layout(root);
            int count = 0;
            for (int i = 0; i < tiles.getChildCount(); i++) {
                View tile = tiles.getChildAt(i);
                if (tile.getVisibility() != View.VISIBLE) continue;
                count++;
                if (tile instanceof TextView) continue;
                String name = String.valueOf(tile.getTag());
                assertEquals(name, dp(root, 120), tile.getWidth());
                assertEquals(name, dp(root, name.equals("fx-ratio") ? 60 : 80), tile.getHeight());
                Bitmap bitmap = render(tile);
                int ink = 0;
                for (int y = 0; y < tile.getHeight(); y++) for (int x = 0; x < tile.getWidth(); x++) {
                    int value = bitmap.getPixel(x, y);
                    if (value != 0xfff8fafc && Color.alpha(value) > 0) ink++;
                }
                if (ink < 10) empty.add(name);
            }
            assertEquals("Visible tiles on page " + stage, counts[stage-1], count);
            if (stage == 1) {
                assertEquals(0xff0ea5e9, pixel(root.findViewWithTag("fx-shapes"), 15, 15));
                assertEquals(0xffe11d48, pixel(root.findViewWithTag("fx-icon"), 60, 40));
            }
            if (stage == 6) {
                assertEquals("none", ((TextView) root.findViewWithTag("picked-label")).getText());
                svgTap(root, "hit", 60, 40, "disc");
                assertEquals(0xff16a34a, pixel(root.findViewWithTag("fx-hit"), 60, 24));
                svgTap(root, "hit", 8, 8, "back");
                svgTap(root, "bars", 25, 38, "bars");
                assertEquals(0xfff59e0b, pixel(root.findViewWithTag("fx-bars"), 25, 38));
                svgTap(root, "bars", 60, 20, "line");
            }
            if (stage == 8) {
                assertEquals(0xfff8fafc, pixel(root.findViewWithTag("fx-mask-lum"), 34, 40));
                assertEquals(0xff2563eb, pixel(root.findViewWithTag("fx-mask-lum"), 50, 40));
            }
            if (stage == 10) assertEquals(0xff2563eb, pixel(root.findViewWithTag("fx-geometry"), 60, 16));
        }
        assertTrue("Blank tiles " + empty, empty.isEmpty());
        tap(root, "page-1");
        assertNotNull(root.findViewWithTag("fx-shapes"));
    }

    private static View ink(View root, String id) {
        ViewGroup tile = root.findViewWithTag("fx-" + id);
        return tile.getChildAt(0);
    }

    static void frames(int count) {
        for (int i = 0; i < count; i++) ShadowLooper.idleMainLooper(16, TimeUnit.MILLISECONDS);
    }

    private static void motion(View root) {
        layout(root);
        assertEquals(1, Native.timerCount());
        assertNull(root.findViewWithTag("skeleton"));
        for (String tag : new String[]{"gif", "once", "zero", "large", "webp", "alpha", "round"}) {
            Motion.Image image = root.findViewWithTag("fx-" + tag);
            assertEquals(dp(root, 64), image.getWidth());
            assertEquals(dp(root, 64), image.getHeight());
            assertNotNull(image.getContentDescription());
            assertTrue(tag + " decoded as " + image.getDrawable(), image.getDrawable() instanceof AnimatedImageDrawable);
        }
        Motion.Image round = root.findViewWithTag("fx-round");
        assertEquals(ImageView.ScaleType.CENTER_CROP, round.getScaleType());
        assertTrue(round.getClipToOutline());
        Motion.Image alpha = root.findViewWithTag("fx-alpha");
        assertEquals(ImageView.ScaleType.FIT_CENTER, alpha.getScaleType());
        assertTrue(round.getTop() > alpha.getTop() || round.getTop() > root.findViewWithTag("fx-gif").getTop());
        View held = ink(root, "held"), spin = ink(root, "spin"), pulse = ink(root, "pulse");
        assertEquals(90, held.getRotation(), .01f);
        assertEquals(dp(root, 32), spin.getWidth());
        assertEquals(dp(root, 12), spin.getHeight());
        assertEquals(dp(root, 16), spin.getLeft());
        assertEquals(dp(root, 26), spin.getTop());
        assertEquals(0, ink(root, "origin").getPivotX(), .01f);
        assertEquals(0, ink(root, "origin").getPivotY(), .01f);
        var gradient = (Forma.Surface) ink(root, "sweep").getBackground();
        assertArrayEquals(new int[]{0xffe2e8f0, 0xff64748b, 0xffe2e8f0}, gradient.getColors());
        var padded = (Forma.Surface) ink(root, "padded").getBackground();
        Charts.Circle circle = (Charts.Circle) ((ViewGroup) ink(root, "svgblur")).getChildAt(0);
        assertNotNull(circle.paint.getMaskFilter());
        frames(20);
        assertEquals(-1, Native.timerDelay(0));
        assertTrue(spin.getRotation() > 0);
        assertTrue(pulse.getScaleX() > .5f && pulse.getScaleX() <= 1.2f);
        assertTrue(ink(root, "tour").getTranslationX() > 0);
        assertEquals(dp(root, 8), ink(root, "steps").getTranslationX(), .51f);
        assertEquals(90, held.getRotation(), .01f);
        assertNotEquals(0xff16a34a, ground(root.findViewWithTag("fx-glow")));
        frames(60);
        assertNull(circle.paint.getMaskFilter());
        assertNull(padded.filtered.getMaskFilter());
        int gray = padded.filtered.getColor();
        assertEquals(Color.red(gray), Color.green(gray));
        assertEquals(Color.red(gray), Color.blue(gray));
        assertNotNull(((Forma.Surface) ink(root, "shadow").getBackground()).filtered);
        tap(root, "page-2");
        ViewGroup skeleton = root.findViewWithTag("skeleton");
        assertEquals(12, skeleton.getChildCount());
        assertNull(root.findViewWithTag("fx-gif"));
        ViewGroup disc = (ViewGroup) ((ViewGroup) skeleton.getChildAt(0)).getChildAt(0);
        assertTrue(disc.getClipToOutline());
        float before = disc.getChildAt(0).getTranslationX();
        frames(16);
        assertTrue(disc.getChildAt(0).getTranslationX() > before);
        tap(root, "page-1");
        assertNull(root.findViewWithTag("skeleton"));
        assertEquals(90, ink(root, "held").getRotation(), .01f);
        assertNull(circle.paint.getMaskFilter());
        assertEquals(-1, Native.timerDelay(0));
    }

    // The original Sparkline test freezes a 420 x 900 market page and checks
    // six rows in both schemes. Android supplies its own Material roles.
    private static void sparkline(View root, boolean night) {
        int width = dp(root, 420), height = dp(root, 900);
        root.measure(View.MeasureSpec.makeMeasureSpec(width, View.MeasureSpec.EXACTLY),
                View.MeasureSpec.makeMeasureSpec(height, View.MeasureSpec.EXACTLY));
        root.layout(0, 0, width, height);
        Material palette = new Material(root.getContext(), night);
        assertEquals(palette.surface, ground(root));
        ViewGroup bar = (ViewGroup) ((ViewGroup) root).getChildAt(0);
        assertEquals(palette.outline, ((Forma.Surface) bar.getBackground()).divider.getColor());
        assertEquals(dp(root, 16), bar.getPaddingLeft());
        assertEquals(dp(root, 10), bar.getPaddingBottom());
        Material.RichButton freeze = root.findViewWithTag("freeze");
        assertEquals(palette.field, ground(freeze));
        assertEquals(palette.field, ground(root.findViewWithTag("tick")));
        TextView title = (TextView) freeze.getChildAt(0);
        assertEquals("Freeze", title.getText());
        assertEquals(palette.ink, title.getCurrentTextColor());
        Charts.Rows rows = root.findViewWithTag("rows");
        assertEquals(40, rows.getCount());
        assertTrue(rows.getChildCount() >= 6 && rows.getChildCount() < 40);
        assertEquals(height, rows.getBottom());
        Charts.Polyline first = root.findViewWithTag("line-c0");
        Charts.Circle pulse = root.findViewWithTag("ring-c0");
        assertEquals(0, first.fraction(0), .001f);
        assertTrue(first.fraction(300) > .5f);
        assertEquals(1, first.fraction(600), .001f);
        assertEquals(0, pulse.opacity(599), .001f);
        assertEquals(.5f, pulse.opacity(600), .001f);
        assertEquals(.5f, pulse.opacity(1800), .001f);
        tap(root, "freeze");
        assertEquals("Run", title.getText());
        int[] colors = {0xfff59e0b, 0xff6366f1, 0xff10b981, 0xffef4444, 0xff0ea5e9, 0xffa855f7};
        int upCount = 0;
        String[] points = new String[6];
        for (int i = 0; i < 6; i++) {
            ViewGroup row = root.findViewWithTag("row-c" + i);
            assertEquals(dp(root, 64), row.getHeight());
            ViewGroup avatar = (ViewGroup) row.getChildAt(0);
            assertEquals(colors[i], ground(avatar));
            assertEquals(Color.BLACK, ((TextView) avatar.getChildAt(0)).getCurrentTextColor());
            TextView ticker = (TextView) ((ViewGroup) row.getChildAt(1)).getChildAt(1);
            assertEquals(palette.variant, ticker.getCurrentTextColor());
            ViewGroup quote = (ViewGroup) row.getChildAt(3);
            assertEquals(dp(root, 104), quote.getWidth());
            TextView change = (TextView) quote.getChildAt(1);
            boolean up = change.getText().toString().startsWith("+");
            if (up) upCount++;
            assertEquals(night ? Color.BLACK : Color.WHITE, change.getCurrentTextColor());
            assertEquals(night ? (up ? 0xff4ade80 : 0xfff87171) : (up ? 0xff15803d : 0xffb91c1c), ground(change));
            Charts.Svg svg = root.findViewWithTag("chart-c" + i);
            assertEquals(dp(root, 96), svg.getWidth());
            assertEquals(dp(root, 32), svg.getHeight());
            assertFalse(svg.getClipChildren());
            Charts.Polyline line = root.findViewWithTag("line-c" + i);
            Charts.Circle ring = root.findViewWithTag("ring-c" + i);
            points[i] = line.points;
            String[] pairs = line.points.split(" ");
            assertEquals(48, pairs.length);
            assertEquals(96, ring.x, .01f);
            assertEquals(Float.parseFloat(pairs[47].split(",")[1]), ring.y, .01f);
            assertEquals(line.stroke, ring.stroke);
            assertEquals(up ? 0xff16a34a : 0xffdc2626, line.stroke);
            assertEquals(1.5f, ring.strokeWidth, .001f);
            assertEquals(1, line.fraction(0), .001f);
            assertEquals(5.269f, ring.sample("r", ring.radius, 0), .01f);
            assertEquals(.311f, ring.opacity(0), .001f);
            assertEquals(ring.opacity(0), ring.opacity(600), .001f);
            svg.draw(new Canvas());
        }
        assertTrue(upCount > 0 && upCount < 6);
        tap(root, "tick");
        for (int i = 0; i < points.length; i++) {
            Charts.Polyline line = root.findViewWithTag("line-c" + i);
            assertEquals(i % 3 != 0, points[i].equals(line.points));
        }
        tap(root, "freeze");
        assertEquals("Freeze", title.getText());
        assertEquals(0, first.fraction(0), .001f);
        assertEquals(0, pulse.opacity(599), .001f);
        long start = first.started;
        ShadowLooper.idleMainLooper(100, TimeUnit.MILLISECONDS);
        tap(root, "tick");
        assertEquals(start, first.started);
        for (int i = 0; i < 40; i++) rows.scrollListBy(dp(root, 64));
        assertEquals(39, rows.getLastVisiblePosition());
        assertNotNull(root.findViewWithTag("row-c39"));
        assertNull(root.findViewWithTag("row-c0"));
    }

    private static Location fix(String provider, double lat, double lon, long age) {
        Location point = new Location(provider);
        point.setLatitude(lat);
        point.setLongitude(lon);
        point.setAccuracy(5);
        point.setTime(System.currentTimeMillis() - age);
        point.setElapsedRealtimeNanos(SystemClock.elapsedRealtimeNanos() - TimeUnit.MILLISECONDS.toNanos(age));
        return point;
    }

    // Robolectric's in-memory permissions and synthetic provider never
    // request coordinates or permissions from a real device.
    private static void moduleFixture(ActivityController<Main> activity, View root) {
        Main main = activity.get();
        ShadowActivity permissions = Shadow.extract(main);
        ShadowLocationManager locations = Shadow.extract(main.getSystemService(LocationManager.class));
        String fused = LocationManager.FUSED_PROVIDER;
        locations.setLocationEnabled(true);
        locations.setProviderEnabled(fused, true);
        TextView status = root.findViewWithTag("status");
        TextView here = root.findViewWithTag("here");
        assertEquals("prompt", status.getText());
        assertEquals("none", here.getText());
        assertEquals(0, Native.geoToken());
        assertNull(permissions.getLastRequestedPermission());
        tap(root, "locate");
        var ask = permissions.getLastRequestedPermission();
        assertArrayEquals(new String[]{ACCESS_FINE_LOCATION, ACCESS_COARSE_LOCATION}, ask.requestedPermissions);
        assertTrue(Native.geoToken() > 0);
        permissions.grantPermissions(ACCESS_COARSE_LOCATION);
        locations.setLastKnownLocation(fused, fix(fused, 12.25, -45.5, 599000));
        main.onRequestPermissionsResult(ask.requestCode, ask.requestedPermissions,
                new int[]{PERMISSION_DENIED, PERMISSION_GRANTED});
        assertEquals("granted", status.getText());
        assertEquals("12.25,-45.5", here.getText());
        assertEquals(0, Native.geoToken());
        assertTrue(locations.getLocationRequests(fused).isEmpty());
        locations.setLastKnownLocation(fused, fix(fused, 1, 2, 601000));
        tap(root, "locate");
        int stale = Native.geoToken();
        assertTrue(stale > 0);
        var request = locations.getLocationRequests(fused).get(0);
        assertEquals(LocationRequest.QUALITY_HIGH_ACCURACY, request.getQuality());
        assertEquals(5000L, request.getIntervalMillis());
        tap(root, "locate");
        assertEquals(0, Native.geoReply(stale, 0, 0, null));
        assertEquals(1, locations.getLocationRequests(fused).size());
        locations.simulateLocation(fix(fused, -7.25, 9.5, 0));
        ShadowLooper.idleMainLooper();
        assertEquals("-7.25,9.5", here.getText());
        locations.removeProvider(fused);
        locations.removeProvider(LocationManager.GPS_PROVIDER);
        tap(root, "locate");
        assertEquals("error POSITION_UNAVAILABLE", here.getText());
        activity.pause();
        permissions.denyPermissions(ACCESS_COARSE_LOCATION, ACCESS_FINE_LOCATION);
        activity.resume();
        assertEquals("prompt", status.getText());
    }

    // The prior grant was revoked. Check an explicit denial in the newly
    // created Activity, including the history used by a later Locate.
    private static void moduleDenied(Main main, View root) {
        ShadowActivity permissions = Shadow.extract(main);
        TextView status = root.findViewWithTag("status");
        TextView here = root.findViewWithTag("here");
        assertEquals("prompt", status.getText());
        tap(root, "locate");
        var ask = permissions.getLastRequestedPermission();
        main.onRequestPermissionsResult(ask.requestCode, ask.requestedPermissions,
                new int[]{PERMISSION_DENIED, PERMISSION_DENIED});
        assertEquals("denied", status.getText());
        assertEquals("error PERMISSION_DENIED", here.getText());
        tap(root, "locate");
        assertEquals(0, Native.geoToken());
        assertEquals("error PERMISSION_DENIED", here.getText());
    }

    private static void listenFixture(View root) {
        assertEquals(-1, Native.geoToken());
        TextView status = root.findViewWithTag("status");
        TextView toggle = root.findViewWithTag("toggle");
        TextView takeover = root.findViewWithTag("take-over");
        TextView answer = root.findViewWithTag("answer");
        assertEquals("unsupported", status.getText());
        assertEquals("This host cannot listen.", ((TextView) root.findViewWithTag("unsupported")).getText());
        assertEquals("/tmp/exact-listen-fixture/echo.sock", ((TextView) root.findViewWithTag("path")).getText());
        assertEquals("Stop", toggle.getText());
        assertEquals("Waits", takeover.getText());
        tap(root, "toggle");
        tap(root, "take-over");
        assertEquals("Listen", toggle.getText());
        assertEquals("Takes over", takeover.getText());
        tap(root, "answer");
        assertEquals("Answer later (0)", answer.getText());
        tap(root, "focus");
        assertTrue(root.isFocused());
        assertEquals(0, Native.takeFocus());
        tap(root, "toggle");
        tap(root, "take-over");
        assertEquals("unsupported", status.getText());
        assertEquals("Stop", toggle.getText());
        assertEquals("Waits", takeover.getText());
    }

    static void tap(View root, String tag) {
        View view = root.findViewWithTag(tag);
        assertNotNull(tag, view);
        assertTrue(tag, view.performClick());
    }

    static Dialog open(View root, String tag) {
        tap(root, tag);
        Dialog dialog = ShadowDialog.getLatestDialog();
        assertNotNull(dialog);
        assertTrue(dialog.isShowing());
        return dialog;
    }

    private static boolean awake(Main main) {
        return (main.getWindow().getAttributes().flags & FLAG_KEEP_SCREEN_ON) != 0;
    }

    // apps/orientation-fixture/test/drive.mjs, with requestedOrientation
    // as the Android observation. Robolectric cannot turn a physical screen.
    private static void orientation(Main main, View root) {
        layout(root);
        View first = root.findViewWithTag("page-none");
        View last = root.findViewWithTag("page-sideways");
        assertTrue(last.getTop() > first.getTop());
        assertTrue(last.getBottom() <= ((View) last.getParent()).getHeight());
        int free = main.getRequestedOrientation();
        int portrait = SCREEN_ORIENTATION_SENSOR_PORTRAIT;
        int landscape = SCREEN_ORIENTATION_SENSOR_LANDSCAPE;
        assertEquals(SCREEN_ORIENTATION_UNSPECIFIED, free);
        assertFalse(awake(main));
        tap(root, "page-portrait");
        assertEquals(portrait, main.getRequestedOrientation());
        tap(root, "page-none");
        assertEquals(free, main.getRequestedOrientation());
        tap(root, "page-current");
        assertEquals(SCREEN_ORIENTATION_LOCKED, main.getRequestedOrientation());
        tap(root, "page-none");
        assertEquals(free, main.getRequestedOrientation());
        tap(root, "page-landscape");
        assertEquals(landscape, main.getRequestedOrientation());
        Dialog alert = open(root, "open-dialog");
        View body = alert.getWindow().getDecorView();
        assertNotNull(body.findViewWithTag("dialog-wakelock"));
        assertTrue(awake(main));
        assertTrue((alert.getWindow().getAttributes().flags & FLAG_KEEP_SCREEN_ON) != 0);
        assertEquals(landscape, main.getRequestedOrientation());
        tap(root, "page-none");
        assertEquals(landscape, main.getRequestedOrientation());
        tap(body, "close-dialog");
        assertFalse(alert.isShowing());
        assertFalse(awake(main));
        open(root, "open-dialog").cancel();
        ShadowLooper.idleMainLooper();
        assertFalse(awake(main));
        assertEquals(-1, Native.dialog());
        tap(root, "page-portrait");
        assertEquals(portrait, main.getRequestedOrientation());
        Dialog sheet = open(root, "open-sheet");
        View sheetBody = sheet.getWindow().getDecorView();
        assertNotNull(sheetBody.findViewWithTag("sheet"));
        assertEquals(landscape, main.getRequestedOrientation());
        tap(sheetBody, "sheet-none");
        assertEquals(portrait, main.getRequestedOrientation());
        tap(sheetBody, "sheet-landscape");
        Dialog over = open(sheetBody, "open-over");
        assertTrue(sheet.isShowing());
        assertEquals(landscape, main.getRequestedOrientation());
        tap(over.getWindow().getDecorView(), "close-over");
        assertFalse(over.isShowing());
        assertTrue(sheet.isShowing());
        tap(sheetBody, "close-sheet");
        assertFalse(sheet.isShowing());
        assertEquals(portrait, main.getRequestedOrientation());
        tap(root, "page-none");
        tap(root, "root-portrait");
        tap(root, "open-landscape");
        assertNotNull(root.findViewWithTag("landscape-screen"));
        assertEquals(landscape, main.getRequestedOrientation());
        tap(root, "landscape-back");
        assertEquals(portrait, main.getRequestedOrientation());
        tap(root, "page-any");
        assertEquals(free, main.getRequestedOrientation());
        tap(root, "page-portrait");
        tap(root, "side-landscape");
        assertEquals(-1, Native.orientation());
        assertEquals(free, main.getRequestedOrientation());
        tap(root, "side-none");
        tap(root, "page-sideways");
        assertEquals(portrait, main.getRequestedOrientation());
        assertEquals("Page: sideways", ((TextView) root.findViewWithTag("page-word")).getText());
    }

    private static int ground(View view) {
        return ((GradientDrawable) view.getBackground()).getColor().getDefaultColor();
    }

    private static void preview(ViewGroup panel, int page, int card, int ink) {
        assertEquals(page, ground(panel));
        assertEquals(ink, ((TextView) panel.getChildAt(0)).getCurrentTextColor());
        assertEquals(card, ground(panel.getChildAt(1)));
    }

    private static void themeFixture(View root, boolean night) {
        layout(root);
        assertEquals("page", root.getTag());
        ViewGroup column = (ViewGroup) ((ViewGroup) root).getChildAt(0);
        ViewGroup light = root.findViewWithTag("light");
        ViewGroup dim = root.findViewWithTag("dim-preview");
        ViewGroup black = root.findViewWithTag("black-preview");
        ViewGroup card = root.findViewWithTag("card");
        assertEquals(night ? 0xff000000 : 0xffffffff, ground(root));
        assertEquals(night ? 0xff16181c : 0xfff1f3f5, ground(card));
        assertEquals(night ? 0xffe7e9ea : 0xff0f1419, ((TextView) column.getChildAt(0)).getCurrentTextColor());
        assertEquals(night ? 0xff71767b : 0xff536471, ((TextView) column.getChildAt(1)).getCurrentTextColor());
        assertEquals((float) dp(root, 12), ((GradientDrawable) card.getBackground()).getCornerRadius(), 0.51f);
        ShadowPaint shadow = Shadow.extract(((Forma.Surface) card.getBackground()).shadow);
        assertEquals(dp(root, 8), shadow.getShadowRadius(), 0.51f);
        assertEquals(dp(root, 2), shadow.getShadowDy(), 0.51f);
        assertEquals(night ? 0x992f3336 : 0x99cfd9de, shadow.getShadowColor());
        var gradient = (Forma.Surface) card.getChildAt(2).getBackground();
        assertEquals(GradientDrawable.Orientation.LEFT_RIGHT, gradient.getOrientation());
        assertArrayEquals(new int[]{0xff1d9bf0, ground(card)}, gradient.getColors());
        ShadowPaint glow = Shadow.extract(gradient.shadow);
        assertEquals(dp(root, 4), glow.getShadowRadius(), 0.51f);
        assertEquals(night ? 0xff1a5c8a : 0xff8ecdf8, glow.getShadowColor());
        Charts.Circle circle = (Charts.Circle) ((ViewGroup) card.getChildAt(3)).getChildAt(0);
        assertEquals(dp(root, 24), circle.getWidth());
        assertEquals(dp(root, 24), circle.getHeight());
        assertEquals(10, circle.radius, 0);
        assertEquals(0xff1d9bf0, circle.stroke);
        assertEquals(night ? 0xff1a5c8a : 0xff8ecdf8, circle.fill);
        circle.draw(new Canvas());
        assertTrue(Math.abs(dim.getWidth() - black.getWidth()) <= 1);
        preview(light, 0xffffffff, 0xfff1f3f5, 0xff0f1419);
        preview(dim, 0xff15202b, 0xff1e2732, 0xfff7f9f9);
        preview(black, 0xff000000, 0xff16181c, 0xffe7e9ea);
        root.findViewWithTag("dim").performClick();
        ShadowLooper.idleMainLooper(500, TimeUnit.MILLISECONDS);
        assertEquals(night ? 0xff15202b : 0xffffffff, ground(root));
        assertEquals(night ? 0xff1e2732 : 0xfff1f3f5, ground(card));
        assertEquals(night ? 0xff2b7bb5 : 0xff8ecdf8, circle.fill);
        root.findViewWithTag("swap").performClick();
        preview(dim, 0xff000000, 0xff16181c, 0xffe7e9ea);
        preview(black, 0xff15202b, 0xff1e2732, 0xfff7f9f9);
        root.findViewWithTag("swap").performClick();
        root.findViewWithTag("black").performClick();
        ShadowLooper.idleMainLooper(500, TimeUnit.MILLISECONDS);
        assertEquals(night ? 0xff000000 : 0xffffffff, ground(root));
        assertEquals(night ? 0xff16181c : 0xfff1f3f5, ground(card));
        preview(dim, 0xff15202b, 0xff1e2732, 0xfff7f9f9);
    }

    private static void formaHost(View root, boolean night) {
        layout(root);
        assertEquals(night ? 0xff000000 : 0xffffffff, ground(root));
        Forma.Swatch window = root.findViewWithTag("android-window");
        Forma.Swatch pinned = root.findViewWithTag("android-pinned");
        assertEquals(dp(root, 60), window.getHeight());
        assertEquals(dp(root, 16), window.inset, 0.51f);
        assertEquals(dp(root, 4), window.ringWidth, 0.51f);
        assertEquals(night ? 0xff64b5f6 : 0xff0a7aff, pinned.fill);
        assertEquals(night ? 0xff284e6d : 0xff023271, pinned.ring);
        // The first Activity flips the axis. The recreated Activity keeps it.
        assertEquals(night ? 0xff64b5f6 : 0xffc8102e, window.fill);
        assertEquals(night ? 0xff284e6d : 0xff57030e, window.ring);
        int before = ShadowLog.getLogsForTag("ExactForma").size();
        window.draw(new Canvas());
        pinned.draw(new Canvas());
        root.findViewWithTag("flip").performClick();
        assertEquals(pinned.fill, window.fill);
        assertEquals(pinned.ring, window.ring);
        window.draw(new Canvas());
        pinned.draw(new Canvas());
        assertEquals(before + (night ? 2 : 3), ShadowLog.getLogsForTag("ExactForma").size());
        assertFalse(root.findViewWithTag("window") instanceof Forma.Swatch);
        assertFalse(root.findViewWithTag("pinned") instanceof Forma.Swatch);
        assertEquals(" ×0", ((TextView) root.findViewWithTag("window-said")).getText());
        assertEquals(" ×0", ((TextView) root.findViewWithTag("pinned-said")).getText());
    }

    // Never open a socket. Observe the worker's connection options and let
    // the test release each response after checking the current UI.
    static final class Reply extends HttpURLConnection {
        final BlockingQueue<Reply> requests;
        final CountDownLatch ready = new CountDownLatch(1);
        final java.io.ByteArrayOutputStream sent = new java.io.ByteArrayOutputStream();
        byte[] bytes;

        Reply(URL url, BlockingQueue<Reply> requests) {
            super(url);
            this.requests = requests;
        }

        @Override public void connect() {}
        @Override public void disconnect() {}
        @Override public boolean usingProxy() { return false; }
        @Override public void setRequestMethod(String method) throws java.net.ProtocolException {
            // The desktop JDK's HttpURLConnection lacks Android's PATCH option.
            if ("PATCH".equals(method)) this.method = method;
            else super.setRequestMethod(method);
        }
        @Override public java.io.OutputStream getOutputStream() { return sent; }
        @Override public int getResponseCode() throws IOException {
            requests.add(this);
            try {
                // The fixture can keep a page pending across several frames and
                // virtual timer ticks. Wall time spent by Robolectric must not
                // turn this into a failed HTTP response. Main.onDestroy interrupts
                // any worker still waiting when the test exits.
                ready.await();
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
                throw new IOException(e);
            }
            return responseCode;
        }
        @Override public long getContentLengthLong() { return -1; }
        @Override public ByteArrayInputStream getInputStream() { return new ByteArrayInputStream(bytes); }

        void reply(int code, String body) {
            responseCode = code;
            bytes = body.getBytes(StandardCharsets.UTF_8);
            ready.countDown();
        }

        String parameter(String key) { return Uri.parse(url.toString()).getQueryParameter(key); }
    }

    static Reply next(BlockingQueue<Reply> requests, String host) throws Exception {
        Reply request = requests.poll(10, TimeUnit.SECONDS);
        assertNotNull("Expected a request to " + host, request);
        assertEquals("https", request.getURL().getProtocol());
        assertEquals(host, request.getURL().getHost());
        assertFalse(request.getInstanceFollowRedirects());
        assertFalse(request.getUseCaches());
        assertTrue(request.getConnectTimeout() > 0);
        assertTrue(request.getReadTimeout() > 0);
        assertEquals("application/json", request.getRequestProperty("Accept"));
        return request;
    }

    static View awaitTag(View root, String tag) throws Exception {
        long end = System.nanoTime() + TimeUnit.SECONDS.toNanos(10);
        do {
            ShadowLooper.idleMainLooper();
            View view = root.findViewWithTag(tag);
            if (view != null) return view;
            Thread.sleep(5);
        } while (System.nanoTime() < end);
        throw new AssertionError("Missing visible " + tag);
    }

    private static void weather(Main main, View root, BlockingQueue<Reply> requests) throws Exception {
        String forecast = "api.open-meteo.com", places = "geocoding-api.open-meteo.com";
        String current = "{\"current\":{\"temperature_2m\":18.6,\"apparent_temperature\":16.2,"
                + "\"wind_speed_10m\":4.9,\"relative_humidity_2m\":62}}";
        assertNull(main.download("http://example.invalid/"));
        TextView city = root.findViewWithTag("city");
        assertEquals("Berlin", city.getText());
        ProgressBar loading = root.findViewWithTag("loading");
        assertTrue(loading.isIndeterminate());
        assertEquals("Loading", loading.getContentDescription());
        Reply berlin = next(requests, forecast);
        assertEquals("52.52", berlin.parameter("latitude"));
        assertEquals("13.41", berlin.parameter("longitude"));
        berlin.reply(503, "");
        String error = "The weather couldn't be reached.";
        assertEquals(error, ((TextView) awaitTag(root, "error")).getText());
        for (int status : new int[]{302, 200}) {
            root.findViewWithTag("retry").performClick();
            assertNotNull(root.findViewWithTag("loading"));
            next(requests, forecast).reply(status, status == 302 ? current : current + " ".repeat(65536));
            assertEquals(error, ((TextView) awaitTag(root, "error")).getText());
        }
        root.findViewWithTag("retry").performClick();
        next(requests, forecast).reply(200, current);
        TextView temp = (TextView) awaitTag(root, "temp");
        assertEquals("19°", temp.getText());
        assertEquals("'tnum'", temp.getFontFeatureSettings());
        assertEquals("Feels like 16°", ((TextView) root.findViewWithTag("feels")).getText());
        assertEquals("Wind 5 km/h · Humidity 62%", ((TextView) root.findViewWithTag("wind")).getText());
        EditText query = root.findViewWithTag("query");
        assertEquals(EditorInfo.IME_ACTION_SEARCH, query.getImeOptions() & EditorInfo.IME_MASK_ACTION);
        query.setText("S");
        for (int i = 0; i < Native.requestCount(); i++) assertEquals(0, Native.requestToken(i));
        query.setText("São");
        assertEquals("São", next(requests, places).parameter("name"));
        int slot = 0;
        while (slot < Native.requestCount() && Native.requestToken(slot) == 0) slot++;
        assertTrue(slot < Native.requestCount());
        int old = Native.requestToken(slot);
        query.setText(" São José ");
        assertEquals(0, Native.respond(slot, old, null));
        Reply empty = next(requests, places);
        assertEquals("São José", empty.parameter("name"));
        empty.reply(200, "{\"results\":[]}");
        assertEquals("No places found.", ((TextView) awaitTag(root, "none")).getText());
        query.setText("Paris");
        next(requests, places).reply(200, "{\"results\":[{\"id\":42,\"name\":\"Paris\","
                + "\"country\":\"France\",\"admin1\":\"Île-de-France\",\"latitude\":48.86,\"longitude\":2.35}]}");
        Material.RichButton row = (Material.RichButton) awaitTag(root, "place-42");
        ViewGroup labels = (ViewGroup) row.getChildAt(0);
        assertEquals(dp(root, 8), labels.getPaddingTop());
        assertEquals(0, labels.getPaddingLeft());
        assertEquals("Paris", ((TextView) labels.getChildAt(0)).getText());
        assertEquals("Île-de-France, France", ((TextView) labels.getChildAt(1)).getText());
        row.performClick();
        assertEquals("Paris", city.getText());
        assertEquals("", query.getText().toString());
        assertNull(root.findViewWithTag("places"));
        Reply paris = next(requests, forecast);
        assertEquals("48.86", paris.parameter("latitude"));
        assertEquals("2.35", paris.parameter("longitude"));
        paris.reply(200, current);
        assertEquals("19°", ((TextView) awaitTag(root, "temp")).getText());
    }

    private static void counter(View root) {
        TextView message = root.findViewWithTag("msg");
        Button inc = root.findViewWithTag("inc");
        Button add = root.findViewWithTag("add");
        assertEquals("hi: 0 (0)", message.getText());
        assertEquals("Inc", inc.getText());
        assertEquals("Add", add.getText());
        inc.performClick();
        assertEquals("hi: 1 (2)", message.getText());
        add.performClick();
        assertEquals("hi!: 7 (14)", message.getText());
    }

    // Match the logical viewport of host/android/reference/specimens.json.
    static int dp(View root, int points) {
        return Math.round(points * root.getResources().getDisplayMetrics().density);
    }

    private static void layout(View root) {
        int width = dp(root, 443), height = dp(root, 986);
        root.measure(View.MeasureSpec.makeMeasureSpec(width, View.MeasureSpec.EXACTLY),
                View.MeasureSpec.makeMeasureSpec(height, View.MeasureSpec.EXACTLY));
        root.layout(0, 0, width, height);
    }

    private static void navigation(View root) {
        Material.NavigationBar bar = root.findViewWithTag("specimen");
        assertEquals(3, bar.getChildCount());
        String[] panels = {"home", "starred", "settings"};
        String[] names = {"Home", "Starred", "Settings"};
        for (int selected : new int[] {0, 2, 1, 0}) {
            if (selected != 0 || bar.getChildAt(1).isSelected()) bar.getChildAt(selected).performClick();
            layout(root);
            assertEquals(root.getHeight(), bar.getBottom());
            assertEquals(dp(root, 80), bar.getHeight());
            for (int i = 0; i < names.length; i++) {
                Material.Tab tab = (Material.Tab) bar.getChildAt(i);
                assertEquals(names[i], tab.getText().toString());
                assertEquals(selected == i, tab.isSelected());
                assertEquals(selected == i, tab.createAccessibilityNodeInfo().isSelected());
                if (i > 0) assertEquals(dp(root, 8), tab.getLeft() - bar.getChildAt(i - 1).getRight());
                View page = root.findViewWithTag("panel-" + panels[i]);
                if (selected == i) {
                    assertNotNull(page);
                    assertEquals(root.getWidth(), page.getWidth());
                    assertEquals(bar.getTop(), page.getHeight());
                } else assertNull(page);
            }
        }
    }

    private static Material.TopBar visibleBar(View view) {
        if (view.getVisibility() != View.VISIBLE) return null;
        if (view instanceof Material.TopBar) return (Material.TopBar) view;
        if (view instanceof ViewGroup) {
            ViewGroup group = (ViewGroup) view;
            for (int i = 0; i < group.getChildCount(); i++) {
                Material.TopBar bar = visibleBar(group.getChildAt(i));
                if (bar != null) return bar;
            }
        }
        return null;
    }

    private static void topBar(Main activity, View root, boolean pushed) {
        layout(root);
        Material.TopBar library = visibleBar(root);
        assertNotNull(library);
        assertEquals(dp(root, 64), library.getHeight());
        assertEquals(root.getWidth(), library.getWidth());
        assertEquals(View.GONE, library.getChildAt(0).getVisibility());
        TextView title = (TextView) library.getChildAt(1);
        assertTrue(title.isAccessibilityHeading());
        assertEquals("Library", title.getText());
        assertEquals(dp(root, 16), title.getLeft() + title.getPaddingLeft());
        assertEquals(0, Native.canBack());
        if (!pushed) return;
        for (boolean viaButton : new boolean[] {true, false}) {
            root.findViewWithTag("push").performClick();
            layout(root);
            assertNull(root.findViewWithTag("push"));
            Material.TopBar detail = visibleBar(root);
            assertEquals(dp(root, 64), detail.getHeight());
            TextView heading = (TextView) detail.getChildAt(1);
            assertEquals("Detail", heading.getText());
            assertEquals(dp(root, 56), heading.getLeft() + heading.getPaddingLeft());
            View up = detail.getChildAt(0);
            assertEquals(View.VISIBLE, up.getVisibility());
            assertEquals(dp(root, 48), up.getWidth());
            assertEquals("Back", up.getContentDescription());
            assertEquals(1, Native.canBack());
            if (viaButton) up.performClick();
            else activity.onBackPressed();
            assertEquals(0, Native.canBack());
            assertSame(library, visibleBar(root));
            assertFalse(activity.isFinishing());
        }
    }

    private static void input(View root) {
        EditText first = root.findViewWithTag("first");
        EditText last = root.findViewWithTag("last");
        TextView full = root.findViewWithTag("full");
        TextView meta = root.findViewWithTag("meta");
        assertTrue(first.requestFocus());
        first.setText("Ada");
        assertEquals("", full.getText());
        assertTrue(last.requestFocus());
        assertEquals("Ada", full.getText());
        last.setText("Lovelace");
        assertEquals("Ada", full.getText());
        last.onEditorAction(EditorInfo.IME_ACTION_DONE);
        assertEquals("Ada Lovelace", full.getText());
        assertEquals("last 2", meta.getText());

        first.requestFocus();
        first.setText("Vitória 🚂");
        first.onEditorAction(EditorInfo.IME_ACTION_DONE);
        assertEquals("Vitória 🚂 Lovelace", full.getText());
        // Rejected edits must also restore the field the user sees.
        first.setText("🚂".repeat(256));
        first.onEditorAction(EditorInfo.IME_ACTION_DONE);
        assertEquals("Vitória 🚂", first.getText().toString());
        assertEquals("last 3", meta.getText());
        last.setText("");
        last.onEditorAction(EditorInfo.IME_ACTION_DONE);
        first.setText("");
        first.onEditorAction(EditorInfo.IME_ACTION_DONE);
        assertEquals("", full.getText());
        assertEquals("last 5", meta.getText());
    }

    private static void dynamicIds(View root) {
        TextView hits = root.findViewWithTag("hits");
        View first = root.findViewWithTag("btn-a");
        first.performClick();
        assertEquals("1", hits.getText());
        root.findViewWithTag("flip").performClick();
        assertSame(first, root.findViewWithTag("btn-b"));
        root.findViewWithTag("btn-a").performClick();
        first.performClick();
        assertEquals("121", hits.getText());
    }

    private static void visibility(View root) {
        TextView zero = root.findViewWithTag("zero");
        Button inc = root.findViewWithTag("inc");
        assertEquals("zero", zero.getText());
        assertNull(root.findViewWithTag("nonzero"));
        assertNull(root.findViewWithTag("reset"));
        inc.performClick();
        assertEquals(View.GONE, zero.getVisibility());
        assertNull(root.findViewWithTag("zero"));
        assertEquals("n=1", root.<TextView>findViewWithTag("nonzero").getText());
        assertEquals("few", root.<TextView>findViewWithTag("few").getText());
        Button reset = root.findViewWithTag("reset");
        assertEquals(View.VISIBLE, reset.getVisibility());
        inc.performClick();
        assertEquals(View.GONE, reset.getVisibility());
        assertNull(root.findViewWithTag("reset"));
        inc.performClick();
        assertEquals("many", root.<TextView>findViewWithTag("many").getText());
        assertNull(root.findViewWithTag("few"));
        root.findViewWithTag("reset").performClick();
        assertEquals(View.VISIBLE, zero.getVisibility());
        assertEquals("zero", root.<TextView>findViewWithTag("zero").getText());
        assertNull(root.findViewWithTag("nonzero"));
    }

    private static void selectWalk(View root) {
        float density = root.getResources().getDisplayMetrics().density;
        assertEquals("root", root.getTag());
        assertEquals(ViewGroup.LayoutParams.MATCH_PARENT, root.getLayoutParams().width);
        assertEquals(Math.round(240 * density), root.getPaddingTop());
        assertEquals(Math.round(4 * density), root.getPaddingLeft());
        View post = root.findViewWithTag("post");
        View inner = post.findViewWithTag("card-inner");
        assertEquals(Math.round(2 * density), inner.getPaddingTop());
        assertEquals("body", inner.<TextView>findViewWithTag("body").getText());
        assertEquals("g", inner.<TextView>findViewWithTag("glyph").getText());
        View frame = root.findViewWithTag("frame");
        assertEquals("panel fill", frame.<TextView>findViewWithTag("panel-fill").getText());
        View other = root.findViewWithTag("outer").findViewWithTag("card-inner");
        assertNotSame(inner, other);
        assertEquals("wrapped", other.<TextView>findViewWithTag("wrapped").getText());
    }

    private static void field(View root, String contract) {
        EditText field = root.findViewWithTag("specimen");
        float density = field.getResources().getDisplayMetrics().density;
        assertEquals(!contract.equals("text-field-disabled"), field.isEnabled());
        assertEquals(Math.round(280 * density), field.getLayoutParams().width);
        assertEquals(Math.round(56 * density), field.getMinHeight());
        boolean empty = contract.equals("text-field-empty");
        assertEquals(empty ? "" : "Moby-Dick", field.getText().toString());
        root.setFocusableInTouchMode(true);
        assertTrue(root.requestFocus());
        if (contract.equals("text-field-focused")) assertTrue(field.requestFocus());
        assertEquals(contract.equals("text-field-focused"), field.hasFocus());
        if (empty) assertEquals("Title", field.getHint());
        assertEquals(Math.round((empty ? 8 : 24) * density), field.getPaddingTop());
    }

    private static void button(Button button, String contract) {
        boolean disabled = contract.endsWith("-disabled");
        boolean tonal = contract.startsWith("tonal-");
        float density = button.getResources().getDisplayMetrics().density;
        assertEquals(!disabled, button.isEnabled());
        assertEquals("Save", button.getText());
        assertEquals(Math.round(40 * density), button.getMinHeight());
        int side = contract.equals("text-button") ? 12 : 24;
        assertEquals(Math.round(side * density), button.getPaddingStart());
        RippleDrawable ripple = (RippleDrawable) button.getBackground();
        GradientDrawable pill = (GradientDrawable) ripple.getDrawable(0);
        int background = pill.getColor().getColorForState(button.getDrawableState(), 0);
        boolean filled = tonal || contract.startsWith("filled-");
        int alpha = disabled ? (tonal ? 31 : 26) : filled ? 255 : 0;
        assertEquals(alpha, Color.alpha(background));
    }

    private static void segments(RadioGroup group) {
        assertEquals("Choice", group.getContentDescription());
        assertEquals(3, group.getChildCount());
        group.measure(View.MeasureSpec.UNSPECIFIED, View.MeasureSpec.UNSPECIFIED);
        String[] names = {"One", "Two", "Three"};
        for (int i = 0; i < names.length; i++) {
            RadioButton item = (RadioButton) group.getChildAt(i);
            assertEquals(names[i], item.getText().toString());
            assertEquals(i == 1, item.isChecked());
            assertEquals(i == 1, item.getCompoundDrawablesRelative()[0] != null);
            assertEquals(group.getChildAt(0).getMeasuredWidth(), item.getMeasuredWidth());
        }
    }

    private static void icon(Button button, String contract) {
        float density = button.getResources().getDisplayMetrics().density;
        boolean titled = contract.endsWith("-icon");
        var glyph = button.getCompoundDrawablesRelative()[0];
        assertNotNull(glyph);
        assertEquals(Math.round((titled ? 18 : 24) * density), glyph.getBounds().width());
        if (titled) {
            assertEquals("Add", button.getText());
            assertEquals(Math.round(8 * density), button.getCompoundDrawablePadding());
        } else {
            assertEquals("Add", button.getContentDescription());
            assertEquals(Math.round(40 * density), button.getMinWidth());
            boolean toggle = contract.equals("icon-toggle-checked");
            var info = button.createAccessibilityNodeInfo();
            assertEquals(toggle, info.isCheckable());
            assertEquals(toggle, info.isChecked());
        }
    }

    private static void windowsDesk(View root) {
        TextView status = root.findViewWithTag("status");
        EditText title = root.findViewWithTag("title");
        EditText body = root.findViewWithTag("body");
        CheckBox pin = root.findViewWithTag("pin");
        Spinner font = root.findViewWithTag("font");
        assertEquals(3, font.getCount());
        assertEquals("Consolas", font.getItemAtPosition(1));
        assertEquals("Welcome to Windows Desk", title.getText().toString());
        assertEquals("Ready", status.getText());
        assertFalse(body.isSingleLine());
        assertTrue(title.isSingleLine());
        float density = root.getResources().getDisplayMetrics().density;
        View sidebar = (View) root.findViewWithTag("samples").getParent();
        assertEquals(Math.round(210 * density), sidebar.getLayoutParams().width);
        assertEquals(Math.round(38 * density), title.getLayoutParams().height);

        root.findViewWithTag("checklist").performClick();
        assertEquals("Today's checklist", title.getText().toString());
        assertTrue(body.getText().toString().contains("TODAY"));
        font.setSelection(1);
        body.setText("Pão\nCafé");
        assertEquals("Unsaved changes", status.getText());
        pin.performClick();
        assertTrue(pin.isChecked());
        assertEquals("Pão\nCafé", body.getText().toString());
        assertEquals(1, font.getSelectedItemPosition());
        root.findViewWithTag("new").performClick();
        assertEquals("Untitled", title.getText().toString());
        assertEquals("", body.getText().toString());
        assertEquals("Ready", status.getText());
        assertFalse(pin.isChecked());
    }
}

package dev.exact.c23;

import android.app.Activity;
import android.content.res.Configuration;
import android.graphics.Insets;
import android.graphics.Matrix;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.os.Build;
import android.os.Bundle;
import android.text.Editable;
import android.text.TextUtils;
import android.text.TextWatcher;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputMethodManager;
import android.widget.AdapterView;
import android.widget.ArrayAdapter;
import android.widget.CompoundButton;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.RadioGroup;
import android.widget.ScrollView;
import android.widget.Spinner;
import android.widget.Switch;
import android.widget.TextView;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.concurrent.ArrayBlockingQueue;
import java.util.concurrent.Future;
import java.util.concurrent.ThreadPoolExecutor;
import java.util.concurrent.TimeUnit;
import javax.net.ssl.HttpsURLConnection;

import static android.view.ViewGroup.LayoutParams.MATCH_PARENT;
import static android.view.ViewGroup.LayoutParams.WRAP_CONTENT;
import static dev.exact.c23.Native.decode;

public final class Main extends Activity {
    // findViewWithTag supports a DOM id as a fallback for commands and
    // navigation. Keep that lookup distinct from an authored testId.
    private static final int DOM_FALLBACK = 0x7f010001;

    private static void bindTag(View view, int node, boolean shown) {
        String id = shown ? decode(Native.id(node)) : "";
        boolean fallback = shown && id.isEmpty();
        if (fallback) id = decode(Native.domId(node));
        view.setTag(id.isEmpty() ? null : id);
        if (fallback && !id.isEmpty()) view.setTag(DOM_FALLBACK, Boolean.TRUE);
        else if (view.getTag(DOM_FALLBACK) != null) view.setTag(DOM_FALLBACK, null);
    }

    static String testId(View view) {
        Object id = view.getTag();
        return id == null || view.getTag(DOM_FALLBACK) != null ? "" : id.toString();
    }

    private View[] views;
    private boolean readsGeometry;
    private Material material;
    private Forma forma;
    private Motion motion;
    private VariableType type;
    private Tour tour;
    Shared shared;
    CanvasGallery gallery;
    private Reflow reflow;
    Player.Factory media = android.media.MediaPlayer::new;
    Streams.Factory sockets = () -> new java.net.Socket(java.net.Proxy.NO_PROXY);
    private Streams streams;
    private Storm storm;
    private Orientation orientation;
    private Navigation navigation;
    private Forms forms;
    private Gestures gestures;
    private Surfaces surfaces;
    private LocationProvider location;
    Fences.Service regions;
    private Fences.Controller fences;
    private Activities activities;
    People.Store store;
    MapView.Tiles tiles;
    private People people;
    Stock stock;
    Badge badge;
    Frame frame;
    Koma koma;
    private Sentry sentry;
    Panes panes;
    private Viewer viewer;
    private Terminal terminal;
    private Fixture fixture;
    LocalChat chat;
    Playlist playlist;
    private boolean sdui;
    private Fieldbook book;
    FileBrowser files;
    Sheet sheet;
    Shop shop;
    Caltrain train;
    Duo duo;
    Sheet.Engine calculator;
    Playlist.Resolver tracks = Playlist::read;
    DocumentSave documentSave;
    private boolean[] metadata;
    private Images images;
    private final boolean modern = Native.modern();
    private Store messages;
    private Settings settings;
    private boolean refreshing;
    private ScrollView page;
    private int focusedEditor = -1;
    private Runnable unregisterBack;
    private ThreadPoolExecutor network;
    private Future<?>[] jobs;
    private int[] tokens;

    interface Connections {
        HttpURLConnection open(URL url) throws IOException;
    }
    Connections connections = url -> (HttpsURLConnection) url.openConnection();

    @SuppressWarnings("deprecation") // Apps targeting SDK 35 already draw edge to edge on Android 15.
    @Override public void onCreate(Bundle saved) {
        Native.bindWorker(getApplication());
        int settingsCount = Native.persistCount();
        if (settingsCount > 0) settings = new Settings(this, settingsCount);
        if (saved == null && Native.sheet()) Native.freshSheet();
        int mode = getResources().getConfiguration().uiMode & Configuration.UI_MODE_NIGHT_MASK;
        boolean dark = Native.dark(0, mode == Configuration.UI_MODE_NIGHT_YES ? 1 : 0) != 0;
        setTheme(dark ? android.R.style.Theme_Material_NoActionBar
                      : android.R.style.Theme_Material_Light_NoActionBar);
        super.onCreate(saved);
        if (Native.usesStore()) messages = new Store(this, sockets, this::refresh);
        if (Build.VERSION.SDK_INT < 35) getWindow().setDecorFitsSystemWindows(false);
        page = new ScrollView(this) {
            @Override protected void measureChildWithMargins(View child, int w, int usedWidth, int h, int usedHeight) {
                // A full-height navigation stack owns the viewport. The
                // scroll view inside the active route owns document scroll.
                if ((forms != null || chat != null || playlist != null || sdui || book != null || files != null || sheet != null
                        || shop != null || train != null || duo != null
                        || (navigation != null || badge != null || frame != null || terminal != null)
                        && Native.fullHeight(0) != 0) && child == views[0]
                        && MeasureSpec.getMode(h) != MeasureSpec.UNSPECIFIED) {
                    int available = MeasureSpec.getSize(h) - usedHeight - getPaddingTop() - getPaddingBottom();
                    child.measure(getChildMeasureSpec(w, usedWidth + getPaddingLeft() + getPaddingRight(),
                                    child.getLayoutParams().width),
                            MeasureSpec.makeMeasureSpec(Math.max(0, available), MeasureSpec.EXACTLY));
                } else super.measureChildWithMargins(child, w, usedWidth, h, usedHeight);
            }

            @Override protected void onMeasure(int widthSpec, int heightSpec) {
                // Commit the new logical viewport before measuring any
                // responsive children, including auto-height paragraphs.
                int width = MeasureSpec.getSize(widthSpec) - getPaddingLeft() - getPaddingRight();
                int height = MeasureSpec.getSize(heightSpec) - getPaddingTop() - getPaddingBottom();
                if (duo != null) duo.viewport(width,height);
                if (type != null && type.viewport(width, height)) refresh();
                super.onMeasure(widthSpec, heightSpec);
            }
        };
        material = new Material(this, dark);
        type = new VariableType(page, this::refresh);
        forma = new Forma(this, material, dark);
        // The canvas owns initial focus. An explicit focus action below
        // can still redirect it to a field before the first frame.
        if (forma.simpleColors) {
            page.setFocusableInTouchMode(true);
            // When a route disappears, ScrollView otherwise grants focus
            // to the first input on the next screen and opens its cursor.
            page.setDescendantFocusability(android.view.ViewGroup.FOCUS_BEFORE_DESCENDANTS);
            page.requestFocus();
        }
        if (Native.faceCount() > 1) tour = new Tour(this, forma, this::refresh);
        orientation = new Orientation(this, material, this::up);
        surfaces = new Surfaces(this, forma, material, this::refresh);
        if (Native.geoToken() >= 0) location = new LocationProvider(this, this::refresh, saved);
        if (Native.fenceToken() >= 0) fences = new Fences.Controller(this, this::refresh, regions, saved);
        if (Native.activityToken() >= 0) activities = new Activities(this, this::refresh, saved);
        if (Native.hasService("tally")) stock = new Stock(this, forma, this::refresh, saved);
        else if (Native.hasService("edit")) badge = new Badge(this, this::refresh);
        else if (Native.hasService("enable")) frame = new Frame(this, this::refresh, saved);
        else if (Native.hasService("captureScreens")) koma = new Koma(this, this::refresh);
        else if (Native.hasService("startReporting")) sentry = new Sentry(sockets, this::refresh);
        else if (Native.serviceCount() > 0) people = new People(this, this::refresh, store, saved);
        page.setBackgroundColor(forma.surface);
        page.setFillViewport(true);
        page.setOnApplyWindowInsetsListener((v, system) -> {
            Insets safe = system.getInsets(WindowInsets.Type.systemBars()
                    | WindowInsets.Type.displayCutout() | WindowInsets.Type.ime());
            v.setPadding(safe.left, safe.top, safe.right, safe.bottom);
            return system;
        });

        int slots = Native.requestCount();
        if (Native.streamCount() != 0) streams = new Streams(sockets, this::refresh);
        tokens = new int[slots];
        if (slots == Storm.SLOTS) storm = new Storm(sockets, this::refresh);
        else if (slots > 0) {
            jobs = new Future<?>[slots];
            int threads = Math.min(2, slots);
            network = new ThreadPoolExecutor(threads, threads, 30, TimeUnit.SECONDS,
                    new ArrayBlockingQueue<>(slots));
            network.allowCoreThreadTimeOut(true);
        }
        views = new View[Native.count()];
        readsGeometry = Native.beginGeometry(-1);
        if (Native.localChat() || Native.chatHistory()) chat = new LocalChat(this, sockets, views, forma);
        if (Native.playlist()) playlist = new Playlist(this, views, forma);
        sdui = Native.sdui();
        if (Native.fieldbook()) book = new Fieldbook(this,forma);
        if (Native.files()) files = new FileBrowser(this,views,forma,surfaces);
        if (Native.sheet()) sheet = new Sheet(this,views,forma,calculator);
        if (Native.shop()) shop = new Shop(this,forma);
        if (Native.caltrain()) train = new Caltrain(this,forma,views);
        if (Native.duo()) duo = new Duo(this,forma,views);
        if (chat != null || playlist != null || sheet != null) documentSave = new DocumentSave(this);
        if (modern && shop == null && train == null && duo == null
                && "main".equals(decode(Native.tag(0))) && Native.inset(0) != 0
                && !decode(Native.navKey(0)).isEmpty())
            forms = new Forms(this, views, forma);
        motion = new Motion(page, views.length, this::timer);
        // Stack absolutely positioned pages on top of the parent's regular
        // row or column. A hidden panel takes no space in the active page.
        boolean[] stacked = new boolean[views.length];
        boolean[] exclusions = new boolean[views.length];
        LinearLayout[] flow = new LinearLayout[views.length];
        Svg.Scene scene = new Svg.Scene(views.length);
        for (int i = 1; i < views.length; i++) {
            if (modern && fixture == null && "article".equals(decode(Native.tag(i)))
                    && !decode(Native.navKey(0)).isEmpty())
                fixture = new Fixture(this, page, views, forma);
            if (modern && panes == null && "reference-page".equals(decode(Native.tag(i))))
                panes = new Panes(this, forma, this::refresh);
            if (modern && playlist == null && gestures == null && (forma.has(i, "gesture") || forma.has(i, "reorderFor")))
                gestures = new Gestures(page, views, forma, this::refresh);
            if (modern && train == null && duo == null && navigation == null && forma.has(i, "navigationBar"))
                navigation = new Navigation(this, page, views, forma, material);
            if (Native.absolute(i) != 0) stacked[Native.parent(i)] = true;
            if (forma.has(i, "wrap-flow")) exclusions[Native.parent(i)] = true;
            if (reflow == null && tour != null && Native.wantsViewport() != 0 && forma.has(i, "wrap-flow"))
                reflow = new Reflow(this, forma, tour, type, views);
            if (shared == null && (forma.has(i, "portal") || forma.has(i, "sharedElement")))
                shared = new Shared(this, forma, views);
            // Only built-in canvases use the terminal and gallery adapters.
            if (forma.has(i, "surface") && !decode(Native.surfaceName(i)).isEmpty()) continue;
            if ("terminal".equals(forma.prop(i, "surface"))) {
                if (terminal == null) terminal = new Terminal(this, page, forma, this::refresh);
            } else if (train == null && gallery == null && forma.has(i, "surface") && "canvas".equals(decode(Native.tag(i)))
                    && !"meter".equals(forma.prop(i, "surface")))
                gallery = new CanvasGallery(this, forma, tour, views);
        }
        int templateEnd = 0;
        for (int i = 0; i < views.length; i++) {
            if (i < templateEnd) continue;
            if (modern && "head".equals(decode(Native.tag(i)))) {
                if (metadata == null) metadata = new boolean[views.length];
                metadata[i] = true;
                continue;
            }
            int parent = Native.parent(i);
            if (parent >= 0 && views[parent] instanceof Spinner) continue;
            if (parent >= 0 && views[parent] instanceof Sdui) continue;
            if (parent >= 0 && scene.owns(parent)) continue;
            templateEnd = Native.listEnd(i);
            int transcript = book == null && files == null && shop == null ? History.template(i) : -1;
            if (transcript >= 0) templateEnd = Native.listEnd(transcript);
            View view = transcript >= 0 ? new History(this, i, transcript, forma, this::refresh)
                    : templateEnd > 0 && Native.textFragments(i) != 0 ? new TextFragments()
                    : templateEnd > 0 ? new Lists(this, forma, i) : scene.create(this, i, this::refresh);
            if (view == null) view = type.row(i, forma);
            if (view == null && shared != null) view = shared.create(i);
            if (view == null && forma.has(i, "surface")) {
                String name = decode(Native.surfaceName(i));
                if (!name.isEmpty()) view = new SurfaceCanvas(this, i, name, this::refresh);
            }
            if (view == null && gallery != null) view = gallery.create(i);
            if (view == null && parent >= 0 && exclusions[parent] && Native.kind(i) == Native.TEXT)
                view = new TextFlow(this, i, forma);
            if (view == null && reflow != null) {
                view = reflow.create(i);
                if (view instanceof Reflow.Deck) templateEnd = ((Reflow.Deck)view).end;
            }
            if (view == null) view = create(i);
            if (view instanceof Orientation.Panel && forma.has(i, "detents"))
                ((Orientation.Panel)view).routed = true;
            if (view instanceof Surfaces.Paragraph) templateEnd = ((Surfaces.Paragraph)view).end;
            if (tour != null) tour.prepare(i, view);
            if (reflow != null) reflow.attach(i, view);
            if (shared != null) shared.prepare(i, view);
            if (view instanceof Shared.Tray) flow[i] = ((Shared.Tray)view).content;
            if (view instanceof LocalChat.Toolbar) flow[i] = ((LocalChat.Toolbar)view).content;
            if (view instanceof Fieldbook) flow[i] = book.content;
            if (view instanceof Reflow.Window) flow[i] = ((Reflow.Window)view).content;
            if (view instanceof Orientation.Scroller) flow[i] = ((Orientation.Scroller) view).content;
            if (view instanceof Surfaces.Sections) flow[i] = ((Surfaces.Sections)view).content;
            if (view instanceof SurfaceCanvas) flow[i] = ((SurfaceCanvas)view).content;
            if (view instanceof LinearLayout) {
                flow[i] = (LinearLayout) view;
                if (stacked[i]) {
                    FrameLayout layer = duo != null ? duo.layer(i) :
                            shop == null ? new FrameLayout(this) : shop.layer(i);
                    if (view instanceof Orientation.Panel) {
                        Orientation.Panel panel = (Orientation.Panel)view;
                        panel.overlay = layer;
                        panel.addView(layer, MATCH_PARENT, MATCH_PARENT);
                        flow[i] = new LinearLayout(this);
                        flow[i].setOrientation(LinearLayout.VERTICAL);
                        layer.addView(flow[i], MATCH_PARENT, MATCH_PARENT);
                    } else {
                        layer.addView(view, MATCH_PARENT, MATCH_PARENT);
                        view = layer;
                    }
                }
            }
            views[i] = view;
            type.attach(i, view, forma);
            surfaces.attach(i, view);
            if (fixture != null) fixture.prepare(i, view);
            if (chat != null) chat.prepare(i, view);
            if (playlist != null) playlist.prepare(i,view);
            if (files != null) files.prepare(i,view);
            if (sheet != null) sheet.prepare(i,view);
            if (shop != null) shop.prepare(i,view);
            if (train != null) train.prepare(i,view);
            if (frame != null) frame.prepare(i, view, forma);
            if (duo != null) duo.prepare(i,view);
            if (forms != null) forms.attach(i, view);
            if (koma != null && forma.has(i, "aria-keyshortcuts")) koma.attach(i, view, forma);
            if (gestures != null) gestures.attach(i, view);
            else if (parent >= 0 && views[parent] instanceof Surfaces.InsetGroup)
                ((Surfaces.InsetGroup)views[parent]).attach(i, view);
            else if (parent >= 0 && Native.listRows(parent) != 0 && !(view instanceof Surfaces.InsetGroup))
                material.listRow(view);
            if (view instanceof TextView && Native.tabular(i) != 0)
                ((TextView) view).setFontFeatureSettings("'tnum'");
            int pad = dp(Native.padding(i));
            int horizontal = dp(Native.paddingX(i));
            int top = dp(Native.paddingTop(i));
            if (horizontal > 0 || pad > 0 || top > 0) view.setPadding(horizontal, top, horizontal, pad);
            if ((Native.minZero(i) & 1) != 0) view.setMinimumWidth(0);
            if ((Native.minZero(i) & 2) != 0) view.setMinimumHeight(0);
            if (view instanceof TextView && Native.fontSize(i) > 0)
                ((TextView) view).setTextSize(TypedValue.COMPLEX_UNIT_DIP, Native.fontSize(i));
            int height = Native.fullHeight(i) != 0 ? MATCH_PARENT : WRAP_CONTENT;
            if (view instanceof Charts.Shape) height = MATCH_PARENT;
            if (Native.height(i) > 0) {
                height = dp(Native.height(i));
                // Fixed-height flex columns use content-box unless the contract opts out.
                if (forma.simpleColors && Native.kind(i) == Native.COLUMN && Native.flex(i) > 0
                        && top + pad > 0 && !"border-box".equals(forma.prop(i, "box-sizing"))) {
                    height += top + pad;
                    if (parent >= 0 && views[parent] instanceof Material.Row && !forma.has(parent, "overflow")
                            && views[parent].getParent() instanceof ViewGroup)
                        ((ViewGroup)views[parent].getParent()).setClipChildren(false);
                }
            }
            // Dialogs and sheets attach to their own window when active.
            if (view instanceof Orientation.Panel || view instanceof Surfaces.Popover) continue;
            if (shared != null && forma.has(i, "portal")) continue;
            if (parent < 0) {
                int width = Native.width(i) > 0 ? dp(Native.width(i)) : MATCH_PARENT;
                if (sentry != null) {
                    int max = dp(Math.round(Forma.number(forma.prop(i, "max-width").replace("rem", "")) * 16));
                    int screen = getResources().getDisplayMetrics().widthPixels;
                    page.addView(view, new FrameLayout.LayoutParams(max > 0 && screen > max ? max : width, height,
                            Gravity.CENTER_HORIZONTAL));
                } else page.addView(view, width, height);
            } else if (Native.absolute(i) != 0) {
                if (duo != null) {
                    ((FrameLayout)views[parent]).addView(view,duo.params(i,height));
                } else if (shop != null) {
                    ((FrameLayout)views[parent]).addView(view,shop.params(i,height));
                } else if (views[parent] instanceof Orientation.Panel) {
                    Orientation.Panel panel = (Orientation.Panel)views[parent];
                    int gravity = forma.has(i, "bottom") ? Gravity.BOTTOM : Gravity.TOP;
                    FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(MATCH_PARENT, height, gravity);
                    lp.bottomMargin = dp(Math.round(Forma.number(forma.prop(i, "bottom"))));
                    panel.overlay.addView(view, lp);
                } else if (forma.has(i, "bottom")) {
                    FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(MATCH_PARENT, height, Gravity.BOTTOM);
                    lp.bottomMargin = dp(Math.round(Forma.number(forma.prop(i, "bottom"))));
                    ((FrameLayout)views[parent]).addView(view, lp);
                } else ((FrameLayout) views[parent]).addView(view, MATCH_PARENT, MATCH_PARENT);
                if (forma.hasInlineOffset(i)) forma.watchInlineOffset(i, view);
            } else if (views[parent] instanceof Charts.Rows) {
                ((Charts.Rows) views[parent]).addRow(view, height);
            } else {
                LinearLayout container = flow[parent];
                boolean row = container.getOrientation() == LinearLayout.HORIZONTAL;
                float grow = Native.flex(i);
                if (book != null && view instanceof Lists) grow = 1;
                if (chat != null && chat.history != null && row && Native.fullHeight(i) != 0)
                    grow = chat.history.split(i, parent, grow);
                if (fixture != null && "tr".equals(decode(Native.tag(parent)))) grow = 1;
                if (terminal != null && forma.has(i, "flex-grow")) grow = Forma.number(forma.prop(i, "flex-grow"));
                if (panes != null && row && forma.prop(i, "width").endsWith("%")) {
                    String percent = forma.prop(i, "width");
                    grow = Forma.number(percent.substring(0, percent.length() - 1));
                    container.setWeightSum(100);
                }
                if (forms != null && forms.stretch(i, parent)) grow = 1;
                if (frame != null && forma.has(i, "flex")) grow = Forma.number(forma.prop(i, "flex"));
                if (modern && row && Native.kind(i) == Native.INPUT && Native.width(i) == 0
                        && !(view instanceof Material.Field && ((Material.Field)view).canvasField)) grow = 1;
                if ((tour == null || reflow != null) && !(book != null && container instanceof Orientation.Wrap)
                        && row && i == parent + 1 && Native.kind(parent) == Native.ROW
                        && "space-between".equals(forma.prop(parent, "justify-content"))) grow = 1;
                boolean aligned = Native.start(parent) != 0 || !forma.prop(parent, "align-items").isEmpty();
                int w = row || aligned ? WRAP_CONTENT : MATCH_PARENT;
                if (view instanceof Navigation.Status) w = WRAP_CONTENT;
                if (view instanceof Material.IconButton && ((Material.IconButton)view).canvas) w = WRAP_CONTENT;
                if (!row && "flex-start".equals(forma.prop(i, "align-self"))) w = WRAP_CONTENT;
                if (Native.fullWidth(i) != 0) w = MATCH_PARENT;
                if (view instanceof Material.Caption) w = MATCH_PARENT;
                if (row && Native.kind(i) == Native.BUTTON && Native.wantsViewport() == 0) {
                    String percent = forma.prop(i, "width");
                    if (percent.endsWith("%")) {
                        grow = Forma.number(percent.substring(0, percent.length() - 1));
                        if (container instanceof Material.Row) container.setWeightSum(100);
                    }
                }
                if (row && grow > 0) w = 0;
                if ((view instanceof Charts.Rows || view instanceof Lists || view instanceof Player
                        || chat != null && view instanceof Images.Photo
                        || view instanceof MapView || view instanceof Orientation.Scroller
                        || view instanceof Badge.Preview || view instanceof Frame
                        || view instanceof Terminal.Board || view instanceof Terminal.Screen
                        || view instanceof History || view instanceof Shared.Photo || stacked[i])
                        && grow > 0 && !row)
                    height = 0;
                if (Native.width(i) > 0) w = dp(Native.width(i));
                if (frame != null && forma.has(i, "border-width") && !"border-box".equals(forma.prop(i, "box-sizing"))) {
                    if (w > 0) w += Math.round(forma.paddingEdge(i, "left") + forma.paddingEdge(i, "right"));
                    if (height > 0) height += Math.round(forma.paddingEdge(i, "top") + forma.paddingEdge(i, "bottom"));
                }
                if (view instanceof Material.CanvasLabel && aligned && w == WRAP_CONTENT
                        && !forma.has(parent, "overflow")) {
                    // The last glyph can extend past its advance. Clip at the
                    // enclosing viewport, as the Android canvas does.
                    container.setClipChildren(false);
                    ((Material.CanvasLabel)view).allowOverhang = true;
                }
                if (view instanceof Fixture.Picture) w = height = WRAP_CONTENT;
                if (playlist != null && view instanceof Player) height = 0;
                if (book != null && !row && grow > 0) height = 0;
                if ((files != null || sheet != null || shop != null || duo != null) && !row && grow > 0) height = 0;
                if (book != null && "hr".equals(decode(Native.tag(i)))) height = dp(1);
                if (row && !aligned && height == WRAP_CONTENT
                        && !(container instanceof Orientation.Wrap)
                        && !(view instanceof Material.Caption)) height = MATCH_PARENT;
                if ("stretch".equals(forma.prop(i, "align-self")) && row) height = MATCH_PARENT;
                if (container instanceof RadioGroup) {
                    boolean fixed = (book != null || forma.simpleColors) && Native.width(i) > 0;
                    container.addView(view, new RadioGroup.LayoutParams(fixed ? w : WRAP_CONTENT,
                            Native.height(i) > 0 ? height : WRAP_CONTENT, fixed ? 0 : 1));
                } else if (container instanceof Material.TopBar && Native.heading(i) != 0) {
                    container.addView(view, new LinearLayout.LayoutParams(0, WRAP_CONTENT, 1));
                } else {
                    int at = "row-reverse".equals(forma.prop(parent, "flex-direction")) ? 0 : -1;
                    container.addView(view, at, new LinearLayout.LayoutParams(w, height, grow));
                }
            }
        }
        refresh();
        if (saved != null) for (View view : views)
            if (view instanceof MapView) ((MapView) view).restore(saved);
        setContentView(page);
        if (Native.inputEvents()) observeEditors();
        int lightBars = WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS
                | WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS;
        getWindow().getInsetsController().setSystemBarsAppearance(dark ? 0 : lightBars, lightBars);
    }

    private int dp(int value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }

    private void up() {
        if (sheet != null) {
            sheet.closeRequest();
            return;
        }
        if (chat != null) {
            chat.closeRequest();
            return;
        }
        if (surfaces.dismiss()) return;
        if ((Native.dialog() >= 0 ? Native.dismiss() : Native.back()) != 0) refresh();
    }

    @Override public boolean dispatchKeyEvent(android.view.KeyEvent event) {
        if (playlist != null && playlist.shortcut(event)) return true;
        if (book != null && book.shortcut(event)) return true;
        if (files != null && Playlist.shortcut(this,views,forma,event,true)) return true;
        if (sheet != null && sheet.shortcut(event)) return true;
        if (chat != null && chat.shortcut(event)) return true;
        return (koma != null && koma.shortcut(event)) || super.dispatchKeyEvent(event);
    }

    // Leave Android's normal task-level Back behavior in place at the root.
    private void syncBack(boolean canBack) {
        if (Build.VERSION.SDK_INT < 33) return;
        if (canBack && unregisterBack == null) {
            var dispatcher = getOnBackInvokedDispatcher();
            android.window.OnBackInvokedCallback callback = this::up;
            dispatcher.registerOnBackInvokedCallback(
                    android.window.OnBackInvokedDispatcher.PRIORITY_DEFAULT, callback);
            unregisterBack = () -> dispatcher.unregisterOnBackInvokedCallback(callback);
        } else if (!canBack && unregisterBack != null) {
            unregisterBack.run();
            unregisterBack = null;
        }
    }

    @SuppressWarnings("deprecation")
    @Override public void onBackPressed() {
        if (chat != null || sheet != null || Native.canBack() != 0) up();
        else super.onBackPressed();
    }

    @Override protected void onResume() {
        super.onResume();
        for (View view : views) if (view instanceof Player) ((Player) view).active(true);
        motion.resume();
        if (location != null) location.resume();
        if (fences != null) fences.resume();
        if (activities != null) activities.resume();
        if (people != null) people.resume();
        if (stock != null) stock.active(true);
        if (frame != null) frame.active(true);
        if (viewer != null) viewer.active(true);
        if (terminal != null) terminal.active(true);
    }

    @Override public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if (focused && activities != null) activities.reconcile();
        if (book != null && !refreshing && Native.bookFocus(focused)) refresh();
    }

    @Override protected void onPause() {
        if (gestures != null) gestures.pause();
        for (View view : views) if (view instanceof Player) ((Player) view).active(false);
        motion.pause();
        if (location != null) location.pause();
        if (fences != null) fences.pause();
        if (activities != null) activities.pause();
        if (people != null) people.pause();
        if (stock != null) stock.active(false);
        if (frame != null) frame.active(false);
        if (viewer != null) viewer.active(false);
        if (terminal != null) terminal.active(false);
        super.onPause();
    }

    @Override protected void onSaveInstanceState(Bundle state) {
        if (location != null) location.save(state);
        if (fences != null) fences.save(state);
        if (activities != null) activities.save(state);
        for (View view : views) if (view instanceof MapView) ((MapView) view).save(state);
        if (people != null) people.save(state);
        if (stock != null) stock.save(state);
        if (frame != null) frame.save(state);
        super.onSaveInstanceState(state);
    }

    @Override public void onRequestPermissionsResult(int requestCode, String[] names, int[] results) {
        super.onRequestPermissionsResult(requestCode, names, results);
        if (location != null && requestCode == LocationProvider.REQUEST) location.answered(names, results);
        if (fences != null) fences.answered(requestCode);
        if (activities != null && requestCode == Activities.REQUEST) activities.answered();
        if (people != null && requestCode == People.REQUEST) people.answered(names);
        if (stock != null && requestCode == Stock.REQUEST) stock.answered();
        if (frame != null && requestCode == Frame.REQUEST) frame.answered();
    }

    @Override protected void onActivityResult(int requestCode, int resultCode, android.content.Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (people != null) people.result(requestCode, resultCode, data);
        if (chat != null && chat.history != null) chat.history.result(requestCode, resultCode, data);
        if (playlist != null) playlist.result(requestCode, resultCode, data);
        if (files != null) files.result(requestCode,resultCode,data);
        if (documentSave != null) documentSave.result(requestCode, resultCode, data);
    }

    @Override public Object onRetainNonConfigurationInstance() {
        if (files != null) return files.retain();
        return playlist == null ? null : playlist.retain();
    }

    @Override protected void onNewIntent(android.content.Intent intent) {
        super.onNewIntent(intent);
        if (sheet != null) sheet.incoming(intent);
    }

    @Override public void onDestroy() {
        if (chat != null) chat.destroy();
        if (koma != null) koma.destroy();
        if (sentry != null) sentry.destroy();
        if (panes != null) panes.destroy();
        if (badge != null) badge.destroy();
        if (images != null) images.destroy();
        if (streams != null) streams.destroy();
        if (storm != null) storm.destroy();
        for (View view : views) if (view instanceof SurfaceCanvas) ((SurfaceCanvas)view).close();
        for (View view : views) if (view instanceof MapView) ((MapView) view).destroy();
        for (View view : views) if (view instanceof Player) ((Player) view).destroy();
        if (playlist != null) playlist.destroy();
        if (files != null) files.destroy();
        if (sheet != null) sheet.destroy();
        if (duo != null) duo.destroy();
        if (location != null) location.destroy();
        if (fences != null) fences.destroy();
        if (activities != null) activities.destroy();
        if (people != null) people.destroy();
        if (messages != null) messages.destroy();
        if (network != null) {
            network.shutdownNow();
            network = null;
        }
        syncBack(false);
        orientation.destroy();
        surfaces.dismiss();
        if (tour != null) tour.destroy();
        if (shared != null) shared.destroy();
        motion.destroy();
        super.onDestroy();
    }

    // readHost() is process-scoped and never opens a connection or persists an identifier.
    private static final class ProcessIdentity {
        static final byte[] JSON = ("\"" + java.util.UUID.randomUUID() + "\"").getBytes(StandardCharsets.UTF_8);
    }
    java.util.function.Supplier<byte[]> processIdentity = () -> ProcessIdentity.JSON;

    // The compiler provides the complete URL. Only response bytes cross JNI.
    // A server cannot redirect a declared source to another endpoint.
    byte[] download(String address) throws IOException {
        return download(address, "GET", new byte[0]);
    }

    byte[] download(String address, String method, byte[] body) throws IOException {
        Studio.Result result = fetch(address, method, body, new Native.Headers(-1));
        return result.status / 100 == 2 ? result.body : null;
    }

    private Studio.Result fetch(String address, String method, byte[] body, Native.Headers headers) throws IOException {
        Studio.Result failed = new Studio.Result(0, null);
        boolean patch = modern && "PATCH".equals(method)
                && address.matches("https://notes[.]example/notes/[0-9]{1,20}")
                && body.length > 0 && body.length <= Native.MAX_RESPONSE;
        if (!patch && (!"GET".equals(method) || body.length != 0)) return failed;
        if (modern && "local:processIdentity".equals(address)) return new Studio.Result(200, processIdentity.get());
        if (modern && Images.ROWS.equals(address)) return new Studio.Result(200, Images.rows(sockets, headers));
        URL url = new URL(address);
        if (!"https".equals(url.getProtocol()) || url.getHost().isEmpty() || url.getUserInfo() != null)
            return failed;
        if ("notes.example".equalsIgnoreCase(url.getHost())
                && !address.matches("https://notes[.]example/notes(/[0-9]{1,20})?")) return failed;
        HttpURLConnection connection = connections.open(url);
        try {
            connection.setConnectTimeout(10000);
            connection.setReadTimeout(10000);
            connection.setInstanceFollowRedirects(false);
            connection.setUseCaches(false);
            connection.setRequestProperty("Accept", "application/json");
            headers.apply(connection);
            if (patch) {
                connection.setRequestMethod("PATCH");
                connection.setRequestProperty("Content-Type", "application/json");
                connection.setDoOutput(true);
                connection.setFixedLengthStreamingMode(body.length);
                try (var out = connection.getOutputStream()) { out.write(body); }
            }
            int status = connection.getResponseCode();
            if (status / 100 != 2) return new Studio.Result(status, null);
            if (connection.getContentLengthLong() > Native.MAX_RESPONSE) return failed;
            try (InputStream input = connection.getInputStream()) {
                ByteArrayOutputStream reply = new ByteArrayOutputStream();
                byte[] chunk = new byte[4096];
                for (;;) {
                    if (Thread.currentThread().isInterrupted()) return failed;
                    int n = input.read(chunk);
                    if (n == -1) return new Studio.Result(status, reply.toByteArray());
                    if (n > Native.MAX_RESPONSE - reply.size()) return failed;
                    reply.write(chunk, 0, n);
                }
            }
        } finally {
            connection.disconnect();
        }
    }

    // C owns request identity and rejects late replies. Only the activity's
    // main thread reads and commits that state, including after a rotation.
    private void syncRequests() {
        for (int i = 0; i < tokens.length; i++) {
            int token = Native.requestToken(i);
            if (tokens[i] == token) continue;
            tokens[i] = token;
            if (chat != null) chat.cancel(i);
            if (jobs[i] != null) {
                jobs[i].cancel(true);
                jobs[i] = null;
                network.purge();
            }
            if (token <= 0) continue;
            int slot = i;
            String url = decode(Native.requestUrl(slot));
            String method = decode(Native.requestMethod(slot));
            byte[] body = Native.requestBody(slot);
            if (chat != null) {
                jobs[i] = network.submit(chat.request(slot, token, method, url, body));
                continue;
            }
            Native.Headers headers = new Native.Headers(slot);
            jobs[i] = network.submit(() -> {
                Studio.Result reply;
                try {
                    reply = modern && (url.startsWith(Studio.ORIGIN + "/") || url.startsWith(Forms.ORIGIN + "/"))
                            ? Studio.fetch(sockets, method, url, body, headers)
                            : fetch(url, method, body, headers);
                } catch (IOException | SecurityException e) {
                    reply = new Studio.Result(0, null);
                }
                Studio.Result result = reply;
                runOnUiThread(() -> {
                    if (network != null && Native.respondStatus(slot, token, result.status, result.body) != 0)
                        refresh();
                });
            });
        }
    }

    private int focusedNode(View view) {
        if (view != null) for (int i = 0; i < views.length; i++) if (views[i] == view) return i;
        return -1;
    }

    private void observeEditors() {
        View initial = page.findFocus();
        if (initial instanceof EditText) focusedEditor = focusedNode(initial);
        page.getViewTreeObserver().addOnGlobalFocusChangeListener((old, next) -> {
            int from = focusedNode(old), to = focusedNode(next);
            // Android can clear the old view before the canvas regains focus.
            // Keep the last editor so its change and blur still reach Contract.
            if (from < 0 && focusedEditor != to) from = focusedEditor;
            focusedEditor = next instanceof EditText ? to : -1;
            if (refreshing) return;
            boolean changed = fieldFocus(from, to, false);
            if (fieldFocus(to, from, true) || changed) refresh();
        });
    }

    // Android fields and buttons send focus transitions but do not synthesize
    // keydown, keyup or keycapture for keyboard or IME edits.
    private boolean fieldFocus(int i, int other, boolean entering) {
        if (i < 0) return false;
        int kind = Native.kind(i);
        if (kind != Native.INPUT && kind != Native.BUTTON) return false;
        prepareAction(i);
        return Native.fieldFocus(i, other, entering ? 1 : 0) != 0;
    }

    void fieldCommand(String id, boolean blur) {
        for (int i = 0; i < views.length; i++) {
            if (!(views[i] instanceof EditText) || Native.visible(i) == 0) continue;
            EditText field = (EditText) views[i];
            if (id == null ? !field.isFocused() : !id.equals(decode(Native.domId(i)))) continue;
            InputMethodManager keyboard = getSystemService(InputMethodManager.class);
            if (blur) {
                if (field.isFocused()) {
                    if (!page.requestFocus() || field.isFocused()) field.clearFocus();
                    keyboard.hideSoftInputFromWindow(field.getWindowToken(), 0);
                }
            } else if (field.isEnabled() && field.isShown() && !"true".equals(forma.prop(i, "readonly"))
                    && field.requestFocus() && field.getShowSoftInputOnFocus()) {
                field.post(() -> {
                    if (field.isFocused() && field.isShown() && field.getShowSoftInputOnFocus())
                        keyboard.showSoftInput(field, 0);
                });
            }
            return;
        }
    }

    private static boolean settlesEdit(TextView field, int action) {
        if (action == EditorInfo.IME_NULL) action = field.getImeOptions() & EditorInfo.IME_MASK_ACTION;
        return action == EditorInfo.IME_ACTION_DONE || action == EditorInfo.IME_ACTION_GO
                || action == EditorInfo.IME_ACTION_SEARCH || action == EditorInfo.IME_ACTION_SEND
                || action == EditorInfo.IME_ACTION_NEXT || action == EditorInfo.IME_ACTION_UNSPECIFIED;
    }

    private void prepareAction(int source) {
        Native.clock();
        sampleGeometry(source);
    }

    private void sampleGeometry(int source) {
        if (!readsGeometry) return;
        Native.beginGeometry(source);
        float density = getResources().getDisplayMetrics().density;
        Matrix matrix = new Matrix();
        RectF box = new RectF();
        for (int i = 0; i < views.length; i++) {
            View view = views[i];
            if (view == null || !view.isLaidOut() || !view.isShown() || Native.domId(i).length == 0) continue;
            matrix.reset();
            view.transformMatrixToGlobal(matrix);
            page.transformMatrixToLocal(matrix);
            box.set(0, 0, view.getWidth(), view.getHeight());
            matrix.mapRect(box);
            Native.setGeometry(i, box.left / density, box.top / density,
                    box.width() / density, box.height() / density);
        }
    }

    private void commit(int i, Material.Field field) {
        if (refreshing || !field.edited) return;
        field.edited = false;
        sampleGeometry(i);
        byte[] value = field.getText().toString().getBytes(StandardCharsets.UTF_8);
        if (Native.input(i, value) == 0 && value.length < 1024) {
            field.edited = true; // An unbound field keeps the user's edit across refreshes.
            return;
        }
        refresh();
    }

    private View create(int i) {
        if (duo != null) {
            View special=duo.create(i);
            if (special!=null) return special;
        }
        if (train != null) {
            View special=train.create(i);
            if (special!=null) return special;
        }
        if (shop != null) {
            View special=shop.create(i);
            if (special!=null) return special;
        }
        if (files != null && "image".equals(decode(Native.tag(i)))) return files.new Picture();
        if (book != null) {
            View v = book.create(i);
            if (v != null) return v;
        }
        if (sdui) {
            View panel = Sdui.mount(this,i);
            if (panel != null) return panel;
        }
        if ((chat != null || playlist != null || files != null || sheet != null && Native.parent(i)==0)
                && LocalChat.toolbar(i,views)) return new LocalChat.Toolbar(this);
        if (playlist != null && "audio".equals(decode(Native.tag(i)))) return new Player(this,i,media,this::refresh);
        if (fixture != null) {
            View element = fixture.create(i);
            if (element != null) return element;
        }
        if (terminal != null) {
            View area = terminal.create(i);
            if (area != null) return area;
        }
        if ("live-video".equals(decode(Native.tag(i))))
            return viewer = new Viewer(this, i, sockets, this::refresh);
        if (panes != null) {
            View pane = panes.create(i);
            if (pane != null) return pane;
        }
        if (forms != null) {
            View form = forms.create(i);
            if (form != null) return form;
        }
        if (frame != null && "camera-preview".equals(decode(Native.tag(i)))) return frame;
        if (frame != null && "space-around".equals(forma.prop(i, "justify-content")))
            return new Frame.Tools(this);
        if (badge != null && "badge-preview".equals(decode(Native.tag(i)))) return badge.preview;
        View special = tour == null ? null : tour.create(i);
        if (special == null) special = surfaces.create(i);
        if (special == null && stock != null) special = stock.create(i);
        if (special != null) return special;
        TextView text;
        switch (Native.kind(i)) {
            case Native.COLUMN:
            case Native.ROW:
                // Small reorder lists have one C node per row. Keep each row attached
                // so a grip can target it after scrolling or moving between columns.
                // Template-backed lists are handled by Lists before create().
                if (gestures != null && gestures.reorders(i)) return new Orientation.Scroller(this);
                View drawing = forma.element(i);
                if (drawing != null) return drawing;
                if ("image".equals(decode(Native.tag(i)))) {
                    if (navigation != null && "symbol:sf/checkmark.circle".equals(decode(Native.icon(i))))
                        return navigation.new Status();
                    if (!modern) return new Motion.Image(this, i, forma.prop(i, "object-fit"));
                    if (images == null) images = new Images(this, sockets, forma, this::refresh);
                    return images.new Photo(i);
                }
                if ("video".equals(decode(Native.tag(i)))) return new Player(this, i, media, this::refresh);
                if ("exact-map".equals(decode(Native.tag(i)))) return new MapView(this, i, tiles, this::refresh);
                if (forma.has(i, "clip-path")) return new Svg.ClipBox(this, forma.prop(i, "clip-path"));
                if ("dialog".equals(decode(Native.tag(i)))) return orientation.panel(false);
                if ((Native.eventMask(i) & Native.SCROLL) != 0 && "scroll".equals(decode(Native.tag(i)))) {
                    String overflow = forma.prop(i, "overflow-x");
                    return new Orientation.Scroller(this, i, "auto".equals(overflow) || "scroll".equals(overflow),
                            this::refresh);
                }
                if ("modal".equals(forma.prop(i, "navigationPresentation"))) return orientation.panel(true);
                if ("wrap".equals(forma.prop(i, "flex-wrap"))) return new Orientation.Wrap(this, dp(Native.gap(i)));
                if ("scroll".equals(decode(Native.tag(i))) && forma.prop(i, "scroll-snap-type").startsWith("x "))
                    return new Shared.Tray(this, true);
                if (gestures != null && "list".equals(decode(Native.tag(i))))
                    return new Orientation.Scroller(this);
                if (Native.parent(i) >= 0 && "scroll".equals(decode(Native.tag(i))))
                    return new Orientation.Scroller(this);
                if ("select".equals(decode(Native.tag(i)))) return new Spinner(this);
                // The Android canvas keeps the authored heading and status
                // children in flow. A modal panel has its own detent control.
                if (!sdui && "header".equals(decode(Native.tag(i)))
                        && (navigation == null || Native.parent(i) >= 0 && views[Native.parent(i)] instanceof Orientation.Panel))
                    return material.new TopBar(this::up);
                if ("tablist".equals(decode(Native.role(i))) && (!forma.simpleColors || Native.height(i) <= 0))
                    return material.new NavigationBar();
                boolean segments = "radiogroup".equals(decode(Native.role(i)));
                LinearLayout box = segments ? new RadioGroup(this)
                        : Native.kind(i) == Native.ROW && forma.simpleColors ? material.new Row(forma.has(i, "opacity"))
                        : forma.simpleColors && forma.has(i, "opacity") ? material.new Layer()
                        : new LinearLayout(this);
                if (segments && !forma.simpleColors) box.setMeasureWithLargestChildEnabled(true);
                boolean flexLink = "link".equals(decode(Native.tag(i)))
                        && "flex".equals(forma.prop(i, "display")) && !forma.has(i, "flex-direction");
                box.setOrientation(Native.kind(i) == Native.ROW || flexLink
                        ? LinearLayout.HORIZONTAL : LinearLayout.VERTICAL);
                return box;
            case Native.INPUT:
                boolean multiline = "textarea".equals(decode(Native.tag(i)));
                Material.Field field = material.new Field(book != null || sheet != null
                        || "none".equals(forma.prop(i, "appearance")),
                        forma.simpleColors && !multiline, forma.fixedPalette);
                surfaces.field(i, field);
                if (book != null) book.limit(field);
                if (multiline) {
                    field.setSingleLine(false);
                    field.setGravity(Gravity.TOP | Gravity.START);
                    field.setVerticalScrollBarEnabled(true);
                }
                boolean onCommit = Native.commitOnly(i) != 0;
                boolean dual = (Native.eventMask(i) & (Native.CHANGE << 19)) != 0;
                boolean acceptsSubmit = dual && Native.acceptsSubmit(i) != 0;
                field.setOnFocusChangeListener((v, focused) -> {
                    if (!focused) commit(i, field);
                    field.label(decode(Native.placeholder(i)));
                });
                field.setOnEditorActionListener((v, action, event) -> {
                    if (dual) {
                        if (!v.isEnabled() || "true".equals(forma.prop(i, "readonly"))) return false;
                        // As in ExactFieldHost, Return inserts a newline unless the textarea submits.
                        if (multiline && !acceptsSubmit) return false;
                        if (event != null) {
                            if (event.getKeyCode() != KeyEvent.KEYCODE_ENTER
                                    && event.getKeyCode() != KeyEvent.KEYCODE_NUMPAD_ENTER) return false;
                            if (event.getAction() != KeyEvent.ACTION_DOWN || event.getRepeatCount() > 0)
                                return acceptsSubmit;
                        } else if (!settlesEdit(v, action)) return false;
                    }
                    commit(i, field);
                    prepareAction(i);
                    boolean changed = dual && Native.fieldCommit(i) != 0;
                    boolean submitted = Native.submit(i) != 0;
                    if (changed || submitted) refresh();
                    return submitted; // Otherwise let Android move focus or dismiss the keyboard.
                });
                field.addTextChangedListener(new TextWatcher() {
                    public void beforeTextChanged(CharSequence s, int start, int count, int after) {}
                    public void onTextChanged(CharSequence s, int start, int before, int count) {}
                    public void afterTextChanged(Editable value) {
                        if (refreshing) return;
                        field.edited = true;
                        if (!onCommit) commit(i, field);
                    }
                });
                text = field;
                break;
            case Native.BUTTON:
            case Native.TOGGLE:
                if (Native.kind(i) == Native.BUTTON) {
                    String labelId = decode(Native.labelId(i));
                    if (Native.richButton(i) != 0 || !labelId.isEmpty()) {
                        Material.RichButton button = material.new RichButton();
                        if (forma.simpleColors && i + 1 < views.length && Native.parent(i + 1) == i
                                && Native.svg(i + 1) != 0 && !forma.has(i, "min-height"))
                            button.setMinimumHeight(0);
                        if (!labelId.isEmpty()) button.inline(labelId);
                        button.setOnClickListener(v -> {
                            prepareAction(i);
                            Native.press(i);
                            refresh();
                        });
                        return button;
                    }
                    String role = decode(Native.role(i));
                    text = "switch".equals(role) ? new Switch(this)
                            : "tab".equals(role) ? material.new Tab(decode(Native.icon(i)), forma,
                                    Native.parent(i) >= 0 && views[Native.parent(i)] instanceof Material.NavigationBar)
                            : "radio".equals(role) ? material.new Segment(forma)
                            : material.button(decode(Native.buttonStyle(i)), decode(Native.icon(i)),
                                    decode(Native.text(i)).isEmpty(), Native.pressed(i), forma, i);
                } else if (Native.radio(i) != 0) text = material.new Radio();
                else text = Native.isSwitch(i) != 0 ? new Switch(this) : material.new Mark();
                text.setOnClickListener(v -> {
                    prepareAction(i);
                    Native.press(i);
                    refresh();
                });
                break;
            case Native.TEXT:
                int owner = Native.parent(i);
                boolean soleLabel = modern && owner >= 0 && views[owner] instanceof Material.RichButton
                        && i == owner + 1 && (i + 1 == views.length || Native.parent(i + 1) != owner);
                boolean caption = soleLabel && "none".equals(forma.prop(owner, "appearance"));
                boolean painted = soleLabel && forma.simpleColors && forma.has(owner, "background-color");
                if (painted) {
                    // A glyph's ink can extend past the label advance into the button padding.
                    Material.RichButton button = (Material.RichButton) views[owner];
                    button.setClipChildren(false);
                    button.setClipToPadding(false);
                }
                // Custom captions use their intrinsic height on the plain
                // canvas. Preserve any minimum set by the author.
                if (caption && forma.simpleColors && !forma.has(owner, "min-height"))
                    views[owner].setMinimumHeight(0);
                int level = Native.heading(i);
                boolean sectionTitle = owner >= 0 && views[owner] instanceof Surfaces.SectionTitle
                        && ((Surfaces.SectionTitle)views[owner]).inset;
                boolean body = forma.simpleColors && level == 0 && (usesBodyFont(i) || sectionTitle);
                if (frame != null) {
                    Material.CanvasLabel label = material.new CanvasLabel();
                    label.canvasCenter = "center".equals(forma.prop(i, "text-align"));
                    text = label;
                } else if (caption || painted) text = material.new Caption(caption);
                else if (forma.simpleColors && (body || level > 0 || forma.has(i, "line-height") || forma.has(i, "opacity")
                        || owner >= 0 && (Native.start(owner) != 0 || forma.has(owner, "align-items"))
                        || forma.has(i, "letter-spacing") || forma.has(i, "text-decoration-line")
                        || forma.has(i, "text-decoration")))
                    text = material.new CanvasLabel();
                else text = new TextView(this);
                text.setTextColor(forma.ink);
                if (modern) text.setIncludeFontPadding(false);
                text.setTextSize(16);
                if (sectionTitle) {
                    text.setTypeface(Typeface.create(Typeface.SANS_SERIF, 600, false));
                    text.setTextColor(forma.color(i, "-exact-secondary-label"));
                }
                if (body && text instanceof Material.CanvasLabel)
                    ((Material.CanvasLabel)text).setPitch(TypedValue.applyDimension(
                            TypedValue.COMPLEX_UNIT_SP, 24, getResources().getDisplayMetrics()));
                if (level > 0) {
                    text.setAccessibilityHeading(true);
                    int parent = Native.parent(i);
                    if (parent >= 0 && views[parent] instanceof Material.TopBar)
                        ((Material.TopBar) views[parent]).title(text);
                    else {
                        text.setTypeface(Typeface.DEFAULT_BOLD);
                        // contract/lower/src/headings.rs maps levels to the
                        // Material sizes and line heights in engine/core/build.rs.
                        if (forma.simpleColors) {
                            text.setTextSize(level == 1 ? 28 : level == 2 ? 24 : level == 3 ? 22 : 16);
                            if (level == 3) text.setTypeface(Typeface.create(Typeface.SANS_SERIF, 600, false));
                            if (text instanceof Material.CanvasLabel && Native.fontSize(i) == 0
                                    && !forma.has(i, "font-size") && !forma.has(i, "line-height")) {
                                int pitch = level == 1 ? 36 : level == 2 ? 32 : level == 3 ? 28 : 24;
                                ((Material.CanvasLabel)text).setPitch(TypedValue.applyDimension(
                                        TypedValue.COMPLEX_UNIT_SP, pitch, getResources().getDisplayMetrics()));
                            }
                        } else text.setTextSize(level == 1 ? 28 : level == 2 ? 22 : 18);
                    }
                }
                material.style(text, decode(Native.font(i)), decode(Native.color(i)));
                break;
            default:
                throw new IllegalStateException("Unsupported Exact node " + i);
        }
        return text;
    }

    // The Material body role carries a 24 sp pitch down to labels.
    // A nested control, another named font or explicit metrics end inheritance.
    private boolean usesBodyFont(int node) {
        for (int i = node; i >= 0; i = Native.parent(i)) {
            if (Native.kind(i) == Native.BUTTON || Native.fontSize(i) > 0
                    || forma.has(i, "font-size") || forma.has(i, "line-height")) return false;
            String font = decode(Native.font(i));
            if (!font.isEmpty()) return "-exact-body".equals(font);
        }
        return false;
    }

    // A projected column expands to text siblings, not fixed-height list rows.
    // The template is always first. Keep any following static children in place.
    private final class TextFragments extends LinearLayout {
        private final ArrayList<Integer> sites = new ArrayList<>();

        TextFragments() {
            super(Main.this);
            setOrientation(VERTICAL);
        }

        void trim(int keep) {
            if (keep >= sites.size()) return;
            removeViews(keep, sites.size() - keep);
            sites.subList(keep, sites.size()).clear();
        }

        boolean mount(int node) {
            int rows = Native.listCount(node), end = Native.listEnd(node), next = 0;
            int gap = dp(Native.gap(node));
            boolean aligned = Native.start(node) != 0 || forma.has(node, "align-items");
            try {
                for (int row = 0; row < rows; row++) {
                    if (Native.listBind(node, row) == 0) throw new IllegalStateException("Invalid row " + row);
                    // Binding the next row overwrites this slice of the native node table.
                    for (int i = node + 1; i < end; ++i) {
                        if (Native.visible(i) == 0 || Native.parent(i) != node || Native.kind(i) != Native.TEXT)
                            continue;
                        if (next < sites.size() && sites.get(next) != i) trim(next);
                        TextView text;
                        if (next == sites.size()) {
                            text = (TextView) Main.this.create(i);
                            int width = Native.width(i) > 0 ? dp(Native.width(i)) : aligned ? WRAP_CONTENT : MATCH_PARENT;
                            int height = Native.height(i) > 0 ? dp(Native.height(i)) : WRAP_CONTENT;
                            LayoutParams params = new LayoutParams(width, height);
                            params.topMargin = dp(Native.marginTop(i)) + (next == 0 ? 0 : gap);
                            addView(text, next, params);
                            sites.add(i);
                        } else text = (TextView) getChildAt(next);
                        bindTag(text, i, true);
                        String label = decode(Native.label(i));
                        text.setContentDescription(label.isEmpty() ? null : label);
                        int side = dp(Native.paddingX(i));
                        text.setPadding(side, dp(Native.paddingTop(i)), side, dp(Native.padding(i)));
                        if (Native.tabular(i) != 0) text.setFontFeatureSettings("'tnum'");
                        if (Native.fontSize(i) > 0)
                            text.setTextSize(TypedValue.COMPLEX_UNIT_DIP, Native.fontSize(i));
                        if (forma.hasLogicalMargins(i)) forma.logicalMargins(i, text, 0, next == 0 ? 0 : gap);
                        forma.apply(i, text);
                        String value = decode(Native.text(i));
                        if (!TextUtils.equals(value, text.getText())) text.setText(value);
                        next++;
                    }
                }
            } finally {
                Native.listBind(node, -1);
            }
            trim(next);
            return next > 0;
        }
    }

    // A fixed horizontal scroller offers its content width to an unsized row.
    // LinearLayout distributes a deficit in proportion to each text width.
    private void fitScrollLabels(int row, int scroll) {
        if (Native.width(row) > 0 || Native.width(scroll) <= 0) return;
        int count = 0;
        long total = 0;
        int end = row + 1;
        for (; end < views.length && Native.parent(end) == row; end++) {
            if (Native.kind(end) != Native.TEXT || Native.width(end) <= 0 || Native.absolute(end) != 0
                    || forma.has(end, "flex-shrink") || Native.flex(end) != 0) return;
            if (Native.visible(end) != 0) {
                total += dp(Native.width(end));
                count++;
            }
        }
        int width = dp(Native.width(scroll)) - 2 * dp(Native.paddingX(scroll));
        int room = width - 2 * dp(Native.paddingX(row)) - (count - 1) * dp(Native.gap(row));
        boolean shrink = count > 1 && room > 0 && room < total;
        ViewGroup.LayoutParams rowParams = views[row].getLayoutParams();
        int target = shrink ? width : WRAP_CONTENT;
        if (rowParams.width != target) {
            rowParams.width = target;
            views[row].setLayoutParams(rowParams);
        }
        for (int i = row + 1; i < end; i++) {
            LinearLayout.LayoutParams child = (LinearLayout.LayoutParams)views[i].getLayoutParams();
            float weight = shrink ? Native.width(i) : 0;
            if (child.weight != weight) {
                child.weight = weight;
                views[i].setLayoutParams(child);
            }
        }
    }

    // Each option belongs to its Spinner's adapter instead of the parent layout.
    private void options(Spinner spinner, int i) {
        ArrayList<String> choices = new ArrayList<>();
        ArrayList<String> values = new ArrayList<>();
        for (int j = i + 1; j < views.length && Native.parent(j) == i; j++) {
            if (Native.visible(j) == 0) continue;
            choices.add(decode(Native.text(j)));
            values.add(decode(Native.option(j)));
        }
        boolean changed = spinner.getAdapter() == null || spinner.getCount() != choices.size();
        for (int j = 0; !changed && j < choices.size(); j++)
            changed = !choices.get(j).equals(spinner.getItemAtPosition(j));
        if (changed) {
            var adapter = new ArrayAdapter<>(this, android.R.layout.simple_spinner_item, choices);
            adapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
            spinner.setAdapter(adapter);
            spinner.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
                @Override public void onNothingSelected(AdapterView<?> parent) {}
                @Override public void onItemSelected(AdapterView<?> parent, View item, int position, long id) {
                    if (refreshing || position < 0 || position >= values.size()) return;
                    String value = values.get(position);
                    if (value.isEmpty() || value.equals(decode(Native.text(i)))) return;
                    prepareAction(i);
                    if (Native.input(i, value.getBytes(StandardCharsets.UTF_8)) != 0) refresh();
                }
            });
        }
        String selected = decode(Native.text(i));
        int index = selected.isEmpty() ? -1 : values.indexOf(selected);
        if (index >= 0 && spinner.getSelectedItemPosition() != index) spinner.setSelection(index);
    }

    private void timer() {
        if (reflow == null) refresh();
        else {
            reflow.animate();
            motion.schedule();
        }
    }

    private void refresh() {
        if (settings != null) settings.save();
        refreshing = true;
        boolean canBack = Native.canBack() != 0;
        syncBack(canBack || chat != null || sheet != null);
        boolean showUp = canBack && Native.dialog() < 0 && Native.modal() < 0;
        boolean[] hasChild = new boolean[views.length];
        String title = null;
        if (shared != null) shared.begin();
        for (int i = 0; i < views.length; i++) {
            if (metadata != null && metadata[i] && Native.visible(i) != 0) title = forma.prop(i, "title");
            View view = views[i];
            if (view == null) continue;
            boolean shown = Native.visible(i) != 0 && (shared == null || shared.shown(i));
            if (duo != null && duo.skipInactive(i,shown)) continue;
            view.setVisibility(shown ? View.VISIBLE : View.GONE);
            // findViewWithTag also visits hidden views. Only expose live testIds.
            bindTag(view, i, shown);
            if (view instanceof Material.RichButton) ((Material.RichButton) view).update(i, shown);
            if (!shown) motion.hide(i);
            if (!shown && view instanceof Lists) ((Lists) view).unmount();
            if (!shown && view instanceof TextFragments) ((TextFragments) view).trim(0);
            if (!shown && view instanceof FileBrowser.Picture) ((FileBrowser.Picture)view).reset();
            if (!shown && view instanceof History) ((History) view).unmount();
            if (!shown && view instanceof Player) ((Player) view).hide(Native.visible(i) == 0);
            if (!shown && view instanceof CanvasGallery.Tile) ((CanvasGallery.Tile)view).reset();
            if (!shown && view instanceof Images.Photo) ((Images.Photo) view).update(false);
            if (view instanceof SurfaceCanvas) ((SurfaceCanvas)view).sync(shown);
            if (!shown && reflow != null) reflow.hide(view);
            if (!shown) continue;
            int parent = Native.parent(i);
            if (parent >= 0 && Native.absolute(i) == 0 && !(view instanceof Orientation.Panel)
                    && !(view instanceof Surfaces.Popover)
                    && !(views[parent] instanceof Charts.Rows)) {
                int gap = hasChild[parent] ? dp(Native.gap(parent)) : 0;
                // Main and scroll flow as blocks unless the author selects
                // a layout that distributes gaps between its children.
                if (gap > 0 && forma.simpleColors && !forma.has(parent, "flex-direction")
                        && !forma.has(parent, "display")) {
                    String tag = decode(Native.tag(parent));
                    if ("main".equals(tag) || "scroll".equals(tag)) gap = 0;
                }
                if (!forma.simpleColors && hasChild[parent] && view instanceof Material.Segment) gap -= dp(1);
                if (duo == null && hasChild[parent] && view instanceof Material.Tab && gap == 0 && Native.width(i) <= 0)
                    gap = dp(8);
                hasChild[parent] = true;
                boolean row = views[parent] instanceof LinearLayout
                        ? ((LinearLayout) views[parent]).getOrientation() == LinearLayout.HORIZONTAL
                        : Native.kind(parent) == Native.ROW;
                if (forma.hasLogicalMargins(i)) {
                    forma.logicalMargins(i, view, row ? gap : 0, row ? 0 : gap);
                } else {
                    LinearLayout.LayoutParams lp = (LinearLayout.LayoutParams) view.getLayoutParams();
                    int top = dp(Native.marginTop(i)) + (row ? 0 : gap);
                    if (lp.getMarginStart() != (row ? gap : 0) || lp.topMargin != top) {
                        lp.setMarginStart(row ? gap : 0);
                        lp.topMargin = top;
                        view.setLayoutParams(lp);
                    }
                }
            } else if (parent < 0 && forma.hasLogicalMargins(i)
                    && view.getLayoutParams() instanceof ViewGroup.MarginLayoutParams) {
                forma.logicalMargins(i, view, 0, 0);
            }
            view.setEnabled(Native.disabled(i) == 0);
            forma.apply(i, view);
            if (view instanceof Images.Photo) ((Images.Photo) view).update(true);
            boolean pressable = view instanceof Material.RichButton
                    || view instanceof android.widget.Button && "none".equals(forma.prop(i, "appearance"));
            if (pressable && forma.simpleColors && !forma.has(i, "opacity")) {
                // Android truncates the layer alpha. The scene rounds it.
                String disabled = forma.prop(i, "disabled-opacity");
                float alpha = disabled.isEmpty() ? .45f : Math.max(0, Math.min(1, Forma.number(disabled)));
                view.setAlpha(view.isEnabled() ? 1f : Math.round(alpha * 255) / 255f);
            }
            if (view instanceof Material.Row && parent >= 0 && views[parent] instanceof Shared.Tray)
                fitScrollLabels(i, parent);
            if (view instanceof Stock.Label) ((Stock.Label)view).showCode(forma.prop(i, "code"));
            if (view instanceof Badge.Preview) ((Badge.Preview)view).setCrop(forma.prop(i, "token"));
            if (shared != null) shared.update(i, view);
            if (gallery != null) gallery.update(i, view);
            if (view instanceof Svg.ClipBox) ((Svg.ClipBox) view).update(forma.prop(i, "clip-path"));
            if (view instanceof TextFlow) view.requestLayout();
            if (view instanceof Svg) ((Svg) view).update(forma);
            else if (view instanceof Motion.Image || "box".equals(decode(Native.tag(i)))
                    && !forma.prop(i, "transition").startsWith("filter "))
                SvgEffects.style(view, forma.prop(i, "filter"));
            if (!(view instanceof VariableType.Row)) motion.update(i, view, forma);
            if (forma.hasInlineOffset(i) || duo == null && (gestures == null || !forma.has(i, "gesture")))
                type.update(i, view, forma);
            String label = decode(Native.label(i));
            if (view instanceof Fixture.Picture || (view instanceof Images.Photo && label.isEmpty()))
                label = forma.prop(i, "alt");
            view.setContentDescription(label.isEmpty() ? null : label);
            if (view instanceof Frame) ((Frame)view).update(i, forma);
            if (frame != null && view.getBackground() instanceof Forma.Surface && forma.has(i, "border-width"))
                ((Forma.Surface)view.getBackground()).canvasBox(forma.paddingEdge(i, "top"),
                        forma.color(i, forma.prop(i, "border-color")), false);
            if (view instanceof Viewer) ((Viewer)view).update(forma);
            if (view instanceof Material.TopBar) ((Material.TopBar) view).update(showUp);
            if (view instanceof Material.Tab ||
                    (view instanceof Material.RichButton && "tab".equals(decode(Native.role(i)))))
                view.setSelected(Native.selected(i) != 0);
            if (view instanceof Spinner) options((Spinner) view, i);
            if (view instanceof Player) ((Player) view).update(forma);
            if (playlist != null) playlist.layout(i,view);
            if (view instanceof Sdui) ((Sdui)view).sync();
            if (book != null) book.update(i,view);
            if (files != null) files.update(i,view);
            if (stock != null) stock.layout(i, view);
            if (view instanceof MapView) ((MapView) view).update(forma);
            surfaces.update(i, view);
            if (shop != null) shop.update(i,view);
            if (train != null) train.update(i,view);
            if (duo != null) duo.update(i,view);
            if (forms != null) forms.update(i, view);
            if (tour != null) tour.update(i, view);
            if (reflow != null) reflow.update(i, view);
            if (view instanceof Charts.Rows) ((Charts.Rows) view).mount();
            if (view instanceof Lists) ((Lists) view).mount();
            if (view instanceof TextFragments) hasChild[i] = ((TextFragments) view).mount(i);
            if (view instanceof History) ((History) view).mount();
            if (view instanceof TextView && !(view instanceof Surfaces.Paragraph)) {
                TextView text = (TextView) view;
                String value = decode(Native.text(i));
                if (fixture != null) value = fixture.content(i, value);
                // Android's canvas uses white-space to select wrapping. Plain
                // labels draw the exact string emitted by the contract.
                if ("normal".equals(forma.prop(i, "white-space")) && Native.kind(i) != Native.TEXT)
                    value = value.trim().replaceAll("\\s+", " ");
                if (view instanceof Tour.DateField) value = ((Tour.DateField)view).format(value);
                // Keep the active IME span and cursor when the event echoes the edit.
                boolean editing = text instanceof Material.Field && (((Material.Field) text).edited
                        || (Native.commitOnly(i) != 0 && Native.hasText(i) == 0));
                if ((chat != null || files != null || duo != null) && "markdown".equals(forma.prop(i, "markup")))
                    LocalChat.format(text, value);
                else if (book != null && "markdown-preview".equals(view.getTag()))
                    book.format(text,value);
                else if (!editing && !TextUtils.equals(value, text.getText())) {
                    text.setText(value);
                    if (text instanceof EditText) ((EditText) text).setSelection(text.length());
                }
                if (text instanceof Material.Field) ((Material.Field) text).label(decode(Native.placeholder(i)));
                if (text instanceof CompoundButton) ((CompoundButton) text).setChecked(Native.checked(i) != 0);
                if (text instanceof Material.Segment) ((Material.Segment) text).update();
                if (text instanceof Material.IconButton) ((Material.IconButton) text).update(Native.pressed(i));
            }
        }
        if (title != null && !TextUtils.equals(title, getTitle())) setTitle(title);
        refreshing = false;
        orientation.sync(views);
        if (navigation != null) navigation.sync();
        if (fixture != null) fixture.sync();
        if (chat != null) chat.sync();
        if (book != null) book.sync();
        if (gestures != null) gestures.sync();
        motion.schedule();
        if (duo != null) duo.sync();
        int target = playlist == null && files == null && sheet == null ? Native.takeFocusTarget() : -1;
        if (target >= 0) {
            views[target].setFocusableInTouchMode(true);
            views[target].requestFocus();
            if ((chat != null || duo != null) && views[target] instanceof EditText)
                getWindow().getInsetsController().show(WindowInsets.Type.ime());
            else getWindow().getInsetsController().hide(WindowInsets.Type.ime());
        }
        int screen = Native.takeFullscreen();
        if (screen >= 0 && views[screen] instanceof Player) ((Player) views[screen]).fullscreen();
        if (Native.takeFocus() != 0) {
            views[0].setFocusableInTouchMode(true);
            views[0].requestFocus();
        }
        if (network != null) syncRequests();
        if (streams != null) streams.sync();
        if (storm != null) storm.sync();
        if (location != null) location.sync();
        if (fences != null) fences.sync();
        if (activities != null) activities.sync();
        if (people != null) people.sync();
        if (stock != null) stock.sync();
        if (badge != null) badge.sync();
        if (frame != null) frame.sync();
        if (koma != null) koma.sync();
        if (sentry != null) sentry.sync();
        if (terminal != null) terminal.sync();
        surfaces.sync();
        if (files != null) files.sync();
        if (sheet != null) sheet.sync();
        if (playlist != null || files != null || sheet != null) Playlist.focus(views);
        if (shared != null) shared.finish();
        if (gallery != null) gallery.capture();
        if (messages != null) messages.sync();
    }

    void refreshRows() { refresh(); }

    void scrollIntoView(String id, String key, boolean end) {
        for (View view : views)
            if (view instanceof History && id.equals(view.getTag())) ((History)view).scrollIntoView(key, end);
            else if (view instanceof Lists && id.equals(view.getTag())) ((Lists)view).scrollIntoView(key);
    }
}

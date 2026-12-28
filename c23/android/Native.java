package dev.exact.c23;

import java.nio.charset.StandardCharsets;
import java.net.HttpURLConnection;
import java.util.LinkedHashMap;

final class Native {
    static {
        System.loadLibrary("exact");
        init();
    }

    static final int COLUMN = 0, ROW = 1, TEXT = 2, BUTTON = 3, INPUT = 4, TOGGLE = 5;
    static final int MAX_RESPONSE = 65535;

    private static ContractWorker worker;
    static void bindWorker(android.app.Application app) {
        ContractWorker next = app instanceof ContractWorker ? (ContractWorker)app : null;
        if (worker != next) {
            worker = next;
            init();
        }
    }
    // The JNI boundary uses standard UTF-8 for all strings, including
    // supplementary characters that cannot pass through NewStringUTF.
    private static byte[] invokeWorker(byte[] name, byte[] args, boolean mutation) {
        if (worker == null) return null;
        String reply = worker.invoke(new String(name, StandardCharsets.UTF_8),
                new String(args, StandardCharsets.UTF_8), mutation);
        return reply == null ? null : reply.getBytes(StandardCharsets.UTF_8);
    }

    private static void init() {
        initLanguage(java.util.Locale.getDefault().toLanguageTag());
    }
    private static native void initLanguage(String tag);
    static void freshSheet() {
        if (sheet() && sheetToken(0)==0) init();
    }
    static native boolean modern();
    static native boolean localChat();
    static native boolean chatHistory();
    static native boolean playlist();
    static native boolean sdui();
    static native boolean fieldbook();
    static native boolean files();
    static native boolean duo();
    static native int duoSegments(int horizontal,int vertical);
    static native int duoFocus(int node,int focused);
    static native int duoTakeBlur();
    static native void duoFrame(int node,double x,double y,double width,double height);
    static native boolean caltrain();
    static native int trainFocus(int node, int focused);
    static native boolean shop();
    static native int shopMore(int node);
    static native int shopScroll(int node,double x,double width);
    static native boolean sheet();
    static native int sheetToken(int slot);
    static native byte[] sheetArgs(int slot);
    static native int sheetReply(int slot,int token,byte[] response);
    static native int filesToken(int slot);
    static native byte[] filesArgs(int slot);
    static native int filesReply(int slot,int token,byte[] response);
    static native int mousePress(int i,int modifiers);
    static native int bookVersion();
    static native byte[] bookData();
    static native boolean bookRestore(byte[] data);
    static native boolean bookDirty();
    static native boolean bookFocus(boolean focused);
    static native byte[] demoText(int index);
    static native double demoValue(int index);
    static native byte[] demoData(int index);
    static native boolean demoAction(int kind);
    static native boolean demoSlider(int index, double value);
    static native byte[] takeFocusId();
    static native int openDocument(byte[] data);
    static native int shortcut(int node, String key, int modifiers);
    static native boolean prevented();
    static native int chatFeed(int i, int token, byte[] chunk, boolean last);
    static native double meterFraction(int i);
    static native int meterPinch(int i, double scale);
    static native int meterTap(int i);
    static native byte[] surfaceName(int node);
    static native int surfaceCount(int node);
    static native byte[] surfaceArgName(int node, int index);
    static native byte[] surfaceArgType(int node, int index);
    static native byte[] surfaceArgJson(int node, int index);
    static native boolean surfacePost(int node, boolean publish, byte[] payload);
    static native int count();
    static native int persistCount();
    static native byte[] persistKey(int index);
    static native byte[] persistJson(int index);
    static native void persistBegin();
    static native boolean persistLoad(int index, byte[] data);
    static native boolean persistApply();
    static native boolean usesStore();
    static native int storeVersion();
    static native byte[] storeData();
    static native int storeLoad(byte[] data);
    static native void storeClient(String id);
    static native byte[] socketUrl();
    static native int socketToken();
    static native int socketEvent(int token, String type, byte[] data);
    static native byte[] socketFrame();
    static native void socketPop();
    static final int CHANGE = 64, MOVEEND = 128, CONTEXTMENU = 256;
    static final int REACHSTART = 512, REACHEND = 1024, SWIPE = 2048;
    static final int SCROLL = 1 << 27;
    static native boolean inputEvents();
    static native int fieldFocus(int node, int related, int entering);
    static native int fieldCommit(int node);
    static native int acceptsSubmit(int node);
    static native byte[] effectKind();
    static native byte[] effectArgs();
    static native void effectPop();
    static native byte[] mapConfig();
    static native int event(int i, int kind, byte[] data);
    static native int serviceCount();
    static native int serviceToken(int slot);
    static native byte[] serviceName(int slot);
    static native byte[] serviceArgs(int slot);
    static native int serviceReply(int slot, int token, byte[] json);
    static native int serviceRefresh(int slot);
    static boolean hasService(String name) {
        for (int i = 0; i < serviceCount(); i++) if (name.equals(decode(serviceName(i)))) return true;
        return false;
    }
    static native byte[] stockUpdate(int slot, int token, byte[] bytes);
    static native int stockCommit(int slot, int token, int saved);
    static native int reportStart(int slot, int token, double epoch);
    static native byte[] reportEnvelope(int slot, int token, byte[] id, double now);
    static native int reportFinish(int slot, int token, int ok);
    static native byte[] page(byte[] path);
    static native int terminalTick(int node, double millis);
    static native int terminalFrame(int node);
    static native double terminalSize(int node);
    static native void terminalZoom(int node, double factor);
    static native void terminalScroll(int node, double lines);
    static native byte[] terminalRow(int node, int row, int shown);
    static native int requestCount();
    static native int streamCount();
    static native int streamToken(int slot);
    static native byte[] streamUrl(int slot);
    static native int streamData(int slot, int token, byte[] data, int count, int boundary);
    static native int streamError(int slot, int token, String reason);
    static native int streamFrames(int slot);
    static native double streamTimestamp(int slot);
    static native int requestToken(int slot);
    static native byte[] requestUrl(int slot);
    static native byte[] requestMethod(int slot);
    static native byte[] requestBody(int slot);
    private static native byte[] requestHeader(int slot, int pair, int value);

    // Read the native strings on the UI thread before launching the request.
    static final class Headers {
        private final LinkedHashMap<String,String> fields = new LinkedHashMap<>();

        Headers(int slot) {
            for (int i = 0; slot >= 0; i++) {
                String name = decode(requestHeader(slot, i, 0));
                if (name.isEmpty()) break;
                fields.put(name, decode(requestHeader(slot, i, 1)));
            }
        }

        void apply(HttpURLConnection connection) {
            fields.forEach(connection::setRequestProperty);
        }

        String lines() {
            StringBuilder result = new StringBuilder();
            fields.forEach((key, value) -> result.append(key).append(": ").append(value).append("\r\n"));
            return result.toString();
        }
    }
    static native int respondStatus(int slot, int token, int status, byte[] json);
    static native int respond(int slot, int token, byte[] json);
    static native int geoToken();
    static native int fenceToken();
    static native int fenceStatus(int available, int state);
    static native int fenceRemove();
    static native byte[] fenceName();
    static native double fenceLatitude();
    static native double fenceLongitude();
    static native double fenceRadius();
    static native int fenceAck(int token, int accepted);
    static native int fenceRestore(byte[] name, double latitude, double longitude, double radius);
    static native int fenceEvent(byte[] name, int inside, double timestamp);
    static native byte[] notificationTitle();
    static native byte[] notificationBody();
    static native void notificationDone();
    static native int geoStatus(int available, int state, int accuracy);
    static native int geoReply(int token, double latitude, double longitude, String error);
    static native int takeFocus();
    static native int frameCount();
    static native int framePercent(int index);
    static native byte[] frameName(int index);
    static native byte[] frameKey(int index);
    static native byte[] frameValue(int index);
    static native byte[] asset(int node);
    static native int timerCount();
    static native int timerToken(int index);
    static native int timerDelay(int index);
    static native int timerFire(int index);
    static native int svg(int node);
    static native int pressable(int node);
    static native int inset(int node);
    static native int eventMask(int node);
    static native int gestureMask(int node);
    static native int gesture(int node, int kind, double x, double y, double scale,
                              double vx, double vy, double vs);
    static native byte[] rowKey(int node);
    static native int reorder(int target, byte[] item, byte[] before, byte[] from);
    static native int flowLine(int node, double x, double y, double width, double height);
    static native double flowLeft(int index);
    static native double flowRight(int index);
    static native int pointer(int node, int kind, double x, double y);
    static native int key(int node, String key, int shift);
    static native int wantsViewport();
    static native int viewport(int width, int height, int reduced, int pointer);
    static native byte[] option(int node);
    static native int submit(int node);
    static native int takeFocusTarget();
    static native int takeFullscreen();
    static native int videoEvent(int node, int kind, double value, String error);
    private static native void setTime(double ms);
    private static final long origin = android.os.SystemClock.uptimeMillis();
    static long nowMs() { return android.os.SystemClock.uptimeMillis() - origin; }
    static void clock() { setTime(nowMs()); }
    static native int activityToken();
    static native int activityEnable(double epoch);
    static native int activityOp();
    static native byte[] activityKind();
    static native byte[] activityId();
    static native byte[] activityTitle();
    static native byte[] activityDetail();
    static native byte[] activityChip();
    static native byte[] activityAlert();
    static native double activityTime();
    static native double activityProgress();
    static native int activityAck(int token, String id, int promoted);
    static native int activityReset();
    static native int activityRestore(String id, int ended, int promoted);
    static native int faceCount();
    static native int faceWeight(int index);
    static native int faceItalic(int index);
    static native byte[] faceName(int index);
    static native byte[] faceData(int index);
    static native int canBack();
    static native byte[] location();
    static native int go(byte[] path);
    static native byte[] detents();
    static native int back();
    static native int dialog();
    static native int dismiss();
    static native int modal();
    static native int wake();
    static native int orientation();
    static native int kind(int node);
    static native int parent(int node);
    static native int start(int node);
    static native int width(int node);
    static native int height(int node);
    static native int fullWidth(int node);
    static native int fullHeight(int node);
    static native int fontSize(int node);
    static native int marginTop(int node);
    static native int minZero(int node);
    static native int isSwitch(int node);
    static native int commitOnly(int node);
    static native int hasText(int node);
    static native int gap(int node);
    static native int padding(int node);
    static native int paddingX(int node);
    static native int paddingTop(int node);
    static native int flex(int node);
    static native int heading(int node);
    static native int visible(int node);
    static native int disabled(int node);
    static native int checked(int node);
    static native int selected(int node);
    static native int absolute(int node);
    static native int richButton(int node);
    static native int tabular(int node);
    static native int listRows(int node);
    static native int listEnd(int node);
    static native int textFragments(int node);
    static native int listVersion(int node);
    static native byte[] listKey(int node, int row);
    static native int scroll(int node, double x, double y);
    static native int listCount(int node);
    static native int listBind(int node, int row);
    static native int listOffset(int node, int row);
    static native int radio(int node);
    static native int pressed(int node);
    static native byte[] role(int node);
    static native byte[] icon(int node);
    static native byte[] tag(int node);
    static native byte[] font(int node);
    static native byte[] color(int node);
    static native int styleCount(int node);
    static native byte[] styleKey(int node, int index);
    static native byte[] styleValue(int node, int index);
    static native float boxEdge(int node, int edge, float rem, float fallback);
    static native float inlineOffset(int node, int right, float width, float rem, float fallback);
    static native int tokenCount();
    static native byte[] tokenName(int index);
    static native byte[] tokenValue(int node, int index, int dark);
    static native boolean inheritedDial(int node, int index, int dark);
    static native int dark(int node, int dark);
    static native byte[] domId(int node);
    static native byte[] navKey(int node);
    static native int captureToken();
    static native int captureNode();
    static native byte[] capturePath();
    static native int captureDone(int token, int width, int height, double scale);
    static native byte[] text(int node);
    static native byte[] label(int node);
    static native byte[] labelId(int node);
    static native byte[] placeholder(int node);
    static native byte[] id(int node);
    static native byte[] buttonStyle(int node);
    static native boolean beginGeometry(int source);
    static native void setGeometry(int node, float x, float y, float width, float height);
    static native int press(int node);
    static native int input(int node, byte[] text);

    // JNI's modified UTF-8 represents supplementary characters as surrogate pairs.
    static String decode(byte[] bytes) {
        return new String(bytes, StandardCharsets.UTF_8);
    }
}

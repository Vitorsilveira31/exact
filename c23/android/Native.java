package dev.exact.c23;

import java.nio.charset.StandardCharsets;

final class Native {
    static {
        System.loadLibrary("exact");
        init();
    }

    static final int COLUMN = 0, ROW = 1, TEXT = 2, BUTTON = 3, INPUT = 4, TOGGLE = 5;
    static final int MAX_RESPONSE = 65535;

    private static native void init();
    static native int count();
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
    static native int timerDelay(int index);
    static native int timerFire(int index);
    static native int svg(int node);
    static native int pressable(int node);
    static native int inset(int node);
    static native int eventMask(int node);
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
    static void clock() { setTime(android.os.SystemClock.uptimeMillis() - origin); }
    static native int faceCount();
    static native byte[] faceName(int index);
    static native byte[] faceData(int index);
    static native int canBack();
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
    static native int tokenCount();
    static native byte[] tokenName(int index);
    static native byte[] tokenValue(int node, int index, int dark);
    static native int dark(int node, int dark);
    static native byte[] domId(int node);
    static native byte[] text(int node);
    static native byte[] label(int node);
    static native byte[] placeholder(int node);
    static native byte[] id(int node);
    static native byte[] buttonStyle(int node);
    static native int press(int node);
    static native int input(int node, byte[] text);

    // JNI's modified UTF-8 represents supplementary characters as surrogate pairs.
    static String decode(byte[] bytes) {
        return new String(bytes, StandardCharsets.UTF_8);
    }
}

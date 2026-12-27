package dev.exact.c23;

import java.nio.charset.StandardCharsets;

final class Native {
    static {
        System.loadLibrary("exact");
        init();
    }

    static final int COLUMN = 0, ROW = 1, TEXT = 2, BUTTON = 3, INPUT = 4, TOGGLE = 5;

    private static native void init();
    static native int count();
    static native int kind(int node);
    static native int parent(int node);
    static native int start(int node);
    static native int width(int node);
    static native int isSwitch(int node);
    static native int gap(int node);
    static native int padding(int node);
    static native int flex(int node);
    static native int heading(int node);
    static native int visible(int node);
    static native int disabled(int node);
    static native int checked(int node);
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

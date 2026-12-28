# Opt-in R8 keep rules for APKs with home screen widgets (P9).
-keep class exact.android.ExactWidget_* {
    public <init>();
}
-keep class exact.android.WidgetConfigure {
    public <init>();
}
-keep class exact.android.WidgetNative {
    public static native <methods>;
}
-keep class exact.android.WidgetValuesNative {
    public static native <methods>;
}
-keep class exact.android.WidgetText {
    public float[] measure(java.lang.String, float, int, int, int, float, float, float, int);
}

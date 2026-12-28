# Opt-in R8 keep rules for APKs that ship precompiled assets/app.ibc (`--features ibex-carrier`, P9).
-keep class exact.android.IbexNative {
    public static native <methods>;
    public static <methods>;
}
-keep class exact.android.AppHttpNative {
    public static native <methods>;
}
-keep class exact.android.AppHttpClient {
    public byte[] step(int, long, java.nio.ByteBuffer);
}
-keep class exact.android.KeptSecretsNative {
    public static native <methods>;
}
-keep class exact.android.KeptSecretsCipher {
    public byte[] seal(boolean, java.lang.String, byte[]);
}

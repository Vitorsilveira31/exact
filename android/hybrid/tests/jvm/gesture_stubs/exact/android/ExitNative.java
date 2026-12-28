package exact.android;

import java.util.Arrays;

/** Stands in for the motion library. The keyframes name how the element looks after each 100 ms. */
public final class ExitNative {
    public static String started = "";
    public static int live = 0;
    private static double[] base;
    private static String[] looks;

    public static long play(byte[] wire, double... look) {
        started = Arrays.toString(look);
        base = Arrays.copyOfRange(look, 2, 8);
        looks = new String(wire).split(";");
        return ++live;
    }

    public static long play(byte[] wire, double width, double height, double x, double y,
        double scaleX, double scaleY, double rotate, double opacity) {
        return play(wire, new double[]{width, height, x, y, scaleX, scaleY, rotate, opacity});
    }

    public static boolean sample(long handle, double seconds, double[] out) {
        int at = (int) Math.round(seconds * 10);
        if (at > looks.length) return false;
        double[] look = at == 0 ? base : Arrays.stream(looks[at - 1].split(" ")).mapToDouble(Double::parseDouble).toArray();
        System.arraycopy(look, 0, out, 0, 6);
        return true;
    }

    public static void end(long handle) { live--; }
}

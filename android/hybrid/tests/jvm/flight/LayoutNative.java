package exact.android;

import java.util.Arrays;
import java.util.HashMap;

/** Stands in for the motion library. Each box is as far along as the test says. */
public final class LayoutNative {
    private static final class Way {
        double[] from;
        double[] to;
        boolean moves;
        double duration;
    }

    private static final HashMap<Long, HashMap<Integer, Way>> WAYS = new HashMap<>();
    private static long last = 0;
    public static double part = 0;

    public static long create() {
        WAYS.put(++last, new HashMap<>());
        return last;
    }
    public static void destroy(long handle) { WAYS.remove(handle); }
    public static void remove(long handle, int id) { WAYS.get(handle).remove(id); }
    public static boolean advance(long handle, double time) { return true; }

    public static boolean observe(long handle, int id, double x, double y, double w, double h,
        int curve, double duration, double delay, double p1, double p2, double p3, double p4) {
        double[] box = {x, y, w, h};
        Way way = WAYS.get(handle).computeIfAbsent(id, key -> new Way());
        way.from = curve < 0 || way.to == null ? box : now(way);
        way.to = box;
        way.moves = curve >= 0 && !Arrays.equals(way.from, box);
        way.duration = duration;
        return true;
    }

    public static double duration(int id) {
        return WAYS.values().stream().filter(ways -> ways.containsKey(id)).findFirst().orElseThrow().get(id).duration;
    }

    public static boolean sample(long handle, int id, double[] out) {
        Way way = WAYS.get(handle).get(id);
        if (way == null || !way.moves || part >= 1) return false;
        System.arraycopy(now(way), 0, out, 0, 4);
        return true;
    }

    private static double[] now(Way way) {
        double[] box = new double[4];
        for (int i = 0; i < 4; i++) box[i] = way.from[i] + (way.to[i] - way.from[i]) * part;
        return box;
    }
}

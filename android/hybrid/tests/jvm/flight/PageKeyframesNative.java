package exact.android;

import java.nio.charset.StandardCharsets;
import java.util.Base64;
import java.util.HashMap;

/** Stands in for the sampler: how a page looks every 10 ms, by the name of its keyframes. */
public final class PageKeyframesNative {
    public static final HashMap<String, double[][]> LOOKS = new HashMap<>();

    public static boolean sample(byte[] wire, double seconds, double[] out) {
        String text = new String(Base64.getDecoder().decode(wire), StandardCharsets.ISO_8859_1);
        for (String name : LOOKS.keySet()) {
            if (!text.contains(name)) continue;
            double[][] looks = LOOKS.get(name);
            int at = Math.min((int) Math.round(seconds * 100), looks.length - 1);
            System.arraycopy(looks[at], 0, out, 0, 8);
            return true;
        }
        return false;
    }
}

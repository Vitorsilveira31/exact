package dev.exact.c23;

import static java.nio.charset.StandardCharsets.UTF_8;

import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.annotation.Config;

/** Check route text at the native boundary, including embedded zero bytes. */
@RunWith(RobolectricTestRunner.class)
@Config(sdk = 35, manifest = Config.NONE)
public class LocationText {
    private static int find(String id) {
        for (int i = 0; i < Native.count(); ++i)
            if (id.equals(new String(Native.id(i), UTF_8))) return i;
        throw new AssertionError("Missing " + id);
    }

    private static void check(String id, String text) {
        String actual = new String(Native.text(find(id)), UTF_8);
        if (!actual.equals(text))
            throw new AssertionError(id + " expected length " + text.length() + ", got " + actual.length());
    }

    @Test public void decodedText() {
        check("query", "");
        if (Native.press(find("controls")) == 0) throw new AssertionError("controls");
        check("query", "\0\177");
        if (Native.go("/item/a%00b?Mixed+Key=ok%00%E2%82%AC".getBytes(UTF_8)) == 0)
            throw new AssertionError("URL rejected");
        check("capture", "a\0b");
        check("query", "ok\0€");
        if (Native.press(find("long")) == 0) throw new AssertionError("long");
        check("query", "x".repeat(512));
        System.out.println("Android JNI text, embedded zeros and long captures passed");
    }
}

package capture;

import android.graphics.Bitmap;
import android.graphics.Color;
import java.io.ByteArrayOutputStream;
import java.nio.charset.StandardCharsets;

import static org.junit.Assert.assertTrue;

// Both Android hosts receive the same PNGs and rows over their own transports.
public final class PhotoData {
    private PhotoData() {}

    public static byte[] png(int width, int height) {
        Bitmap b = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888);
        b.eraseColor(Color.BLACK);
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        assertTrue(b.compress(Bitmap.CompressFormat.PNG, 100, out));
        b.recycle();
        return out.toByteArray();
    }

    public static byte[] rows() {
        StringBuilder json = new StringBuilder("[");
        for (int i = 0; i < 12; i++) {
            if (i != 0) json.append(',');
            json.append("{\"id\":").append(i).append(",\"url\":\"http://127.0.0.1:1/")
                    .append(i == 11 ? "slow" : "image").append("\"}");
        }
        return json.append(']').toString().getBytes(StandardCharsets.UTF_8);
    }
}

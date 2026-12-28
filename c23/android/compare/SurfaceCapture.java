package capture;

import android.content.res.Configuration;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.view.View;
import java.io.File;
import java.io.FileOutputStream;
import java.nio.file.Files;

public final class SurfaceCapture {
    public static final int WIDTH = 402;
    public static final int HEIGHT = 920;
    public static final String QUALIFIERS = "w402dp-h920dp-notnight-mdpi";
    public static final String REPLY = "[{\"id\":31,\"title\":\"Canvas bag\"},{\"id\":45,\"title\":\"Flask\"}]";
    public static final String BOARD = "{\"design\":\"original\",\"bounds\":{\"live\":1,\"refreshes\":2},\"cards\":["
            + "{\"name\":\"notes\",\"host\":\"web\",\"live\":false,\"current\":true,\"refreshing\":false}]}";
    public static final String ACCEPTED = "{\"accepted\":true}";
    public static final String LOCKED = "{\"accepted\":false,\"refused\":"
            + "{\"code\":\"readonly\",\"message\":\"Locked\",\"fix\":\"Choose another token\"}}";
    public static final String APP = System.getProperty("contract");
    public static final File OUT = new File(System.getProperty("outdir"));

    public static void layout(View view) {
        Configuration config = view.getResources().getConfiguration();
        if (view.getResources().getDisplayMetrics().density != 1.0f || config.fontScale != 1.0f ||
                (config.uiMode & Configuration.UI_MODE_NIGHT_MASK) != Configuration.UI_MODE_NIGHT_NO)
            throw new AssertionError("Unexpected metrics: " + config);
        for (int pass = 0; pass < 2; ++pass) {
            view.measure(View.MeasureSpec.makeMeasureSpec(WIDTH, View.MeasureSpec.EXACTLY),
                         View.MeasureSpec.makeMeasureSpec(HEIGHT, View.MeasureSpec.EXACTLY));
            view.layout(0, 0, WIDTH, HEIGHT);
        }
        if (view.getWidth() != WIDTH || view.getHeight() != HEIGHT)
            throw new AssertionError("Unexpected viewport");
    }

    public static void draw(View view, String phase, String data) throws Exception {
        layout(view);
        Bitmap img = Bitmap.createBitmap(WIDTH, HEIGHT, Bitmap.Config.ARGB_8888);
        view.draw(new Canvas(img));
        if (!OUT.isDirectory() && !OUT.mkdirs()) throw new AssertionError("Cannot open "+OUT);
        try (FileOutputStream sink = new FileOutputStream(new File(OUT, phase + ".png"))) {
            if (!img.compress(Bitmap.CompressFormat.PNG, 100, sink)) throw new AssertionError("PNG");
        }
        Files.writeString(new File(OUT, phase + ".tsv").toPath(), data);
        img.recycle();
        System.out.println(APP + " / " + phase + " rendered");
    }
}

package exact.android;

import android.app.Activity;
import android.content.Context;
import android.graphics.Insets;
import android.view.RoundedCorner;
import android.view.View;
import android.view.WindowInsets;
import java.util.ArrayList;
import java.util.List;
import kotlin.Unit;

final class DisplayCornerTest {
    private DisplayCornerTest() {}

    private static final class Window extends CornerInsets {
        final View view = new View(new Context());

        boolean read(WindowInsets insets) { return readCorner(view, insets, 2f); }

        float sent() {
            sendCorner(1, 0);
            return CornerNative.sent;
        }
    }

    /** Radii in pixels, with a negative number for a corner that Android does not report. */
    private static WindowInsets corners(int... radii) {
        WindowInsets insets = new WindowInsets(Insets.of(0, 0, 0, 0));
        for (int i = 0; i < 4; i++) {
            if (radii[i] >= 0) insets.cornersForTest[i] = new RoundedCorner(i, radii[i], 0, 0);
        }
        return insets;
    }

    private static void expect(Object expected, Object actual, String label) {
        if (!expected.equals(actual)) throw new AssertionError(label + ": expected " + expected + ", got " + actual);
    }

    static void run() {
        SdkLevel.at(31, () -> {
            Window window = new Window();
            expect(Float.NaN, window.sent(), "before a reading");
            expect(false, window.read(corners(-1, -1, -1, -1)), "a square display changes nothing");
            expect(true, window.read(corners(96, 100, 60, 60)), "the first radius");
            expect(50f, window.sent(), "the largest radius in dp");
            expect(false, window.read(corners(100, 96, 60, 60)), "the same radius in a turned window");
            expect(true, window.read(corners(-1, -1, 60, 48)), "a window in the lower half");
            expect(30f, window.sent(), "the largest of the corners it has");
            // The insets that reach the page can lack what the window has.
            window.view.rootInsetsForTest = corners(96, 96, 96, 96);
            expect(true, window.read(corners(-1, -1, -1, -1)), "the window's own corners");
            expect(48f, window.sent(), "the radius of the window");
            window.view.rootInsetsForTest = null;
            expect(true, window.read(corners(-1, -1, -1, -1)), "no corner left");
            expect(Float.NaN, window.sent(), "a window away from the corners");
        });
        SdkLevel.at(30, () -> {
            Window window = new Window();
            expect(false, window.read(corners(96, 96, 96, 96)), "Android 11 reports no corner");
            expect(Float.NaN, window.sent(), "Android 11");
        });
        aWindowReportsItsSizeAndRadiusTogether();
        System.out.println("DisplayCornerTest passed");
    }

    /** Each report starts a turn of the session, which reads the radius of that moment. */
    private static void aWindowReportsItsSizeAndRadiusTogether() {
        List<String> reports = new ArrayList<>();
        ExactWindowInsets[] window = new ExactWindowInsets[1];
        SdkLevel.at(29, () -> window[0] = new ExactWindowInsets(new Activity(), 2f, sample -> {
            window[0].sendCorner(1, 0);
            reports.add(sample.getHeight() + " " + CornerNative.sent);
            return Unit.INSTANCE;
        }));
        View page = new View(new Context());
        SdkLevel.at(31, () -> {
            page.setSizeForTest(800, 1600);
            window[0].readInsets(page, corners(96, 96, 96, 96));
            expect(List.of("800.0 48.0"), reports, "a full window");
            window[0].readInsets(page, corners(96, 96, 96, 96));
            expect(1, reports.size(), "the same window");
            page.setSizeForTest(800, 800);
            window[0].readInsets(page, corners(60, 60, -1, -1));
            expect(List.of("400.0 30.0"), reports.subList(1, reports.size()), "a split window");
            window[0].readInsets(page, corners(-1, -1, -1, -1));
            expect(List.of("400.0 NaN"), reports.subList(2, reports.size()), "a window that only moved");
        });
    }
}

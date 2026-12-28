package exact.android;

import android.animation.ValueAnimator;
import android.content.Context;
import android.content.res.AssetManager;
import android.graphics.Canvas;
import android.os.SystemClock;
import exact.android.images.ImageStore;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.Map;
import java.util.Set;
import kotlin.Unit;

/** An image shows its stand-in until its own picture is ready, and fades only then. */
final class ImageFadeTest {
    private static final String PHOTO = "https://example.com/photo.png", OTHER = "https://example.com/other.png",
            SMALL = "https://example.com/small.png";
    /** The width that each picture is drawn at tells them apart. */
    private static final int LARGE_SIDE = 80, OTHER_SIDE = 60, SMALL_SIDE = 20;

    private final SceneState scene = new SceneState();
    private final ImageStore images = new ImageStore();
    private final SceneNode image = new SceneNode(1);
    private final ExactCanvasView view;
    private long now = 1000;

    private ImageFadeTest(String placeholder, float fade) {
        ValueAnimator.enabled = true;
        images.sides.put(PHOTO, LARGE_SIDE);
        images.sides.put(OTHER, OTHER_SIDE);
        images.sides.put(SMALL, SMALL_SIDE);
        var context = new Context();
        context.getResources().getDisplayMetrics().density = 1;
        view = new ExactCanvasView(context, scene, new TextMeasurer(1, null, null), images,
                new ExactVectorRenderer(new AssetManager()), new ExactThemeState(),
                (revision, id, generation) -> Unit.INSTANCE, (id, y) -> Unit.INSTANCE,
                (revision, id, generation, kind, value) -> Unit.INSTANCE, () -> Unit.INSTANCE);
        view.setSizeForTest(400, 400);
        image.setKind(SceneKt.KIND_IMAGE);
        image.setObjectFit(SceneMetadataKt.FIT_NONE);
        image.setWidth(100);
        image.setHeight(100);
        scene.getNodes().put(1, image);
        scene.setRoots(new int[]{1});
        source(PHOTO);
        standIn(placeholder, fade);
    }

    private void source(String url) {
        image.setImageUrl(url);
        scene.getImageNodesByUrl().clear();
        scene.getImageNodesByUrl().put(url, new java.util.HashSet<>(Set.of(1)));
    }

    private void standIn(String url, float fade) {
        byte[] text = url.getBytes(StandardCharsets.UTF_8);
        var row = ByteBuffer.allocate(9 + text.length).order(ByteOrder.LITTLE_ENDIAN);
        row.put((byte) 0x2e).putFloat(fade).putInt(text.length).put(text).flip();
        ImageFadeKt.readStandIn(scene, image, row);
        if (row.hasRemaining()) throw new AssertionError("unread stand-in");
    }

    /** The pictures of a frame [ms] after the last, as their width and the part of them that shows. */
    private List<String> after(long ms) {
        now += ms;
        SystemClock.setUptimeMillisForTest(now);
        images.asked.clear();
        var screen = new Canvas();
        view.draw(screen);
        var drawn = new ArrayList<String>();
        int alpha = 255;
        for (var op : screen.ops) {
            if (op.op.startsWith("saveLayer")) alpha = op.alpha;
            if (op.op.equals("drawBitmap")) drawn.add(Math.round(op.r - op.l) + " " + alpha);
        }
        return drawn;
    }

    private static void expect(String label, List<String> actual, String... pictures) {
        if (!actual.equals(List.of(pictures))) {
            throw new AssertionError(label + ": expected " + List.of(pictures) + ", got " + actual);
        }
    }

    private boolean uses(String url) { return scene.getImageNodesByUrl().containsKey(url); }

    private static void check(boolean ok, String label) {
        if (!ok) throw new AssertionError(label);
    }

    private static void fadesOnce() {
        var test = new ImageFadeTest(SMALL, 200);
        test.images.missing.addAll(Set.of(PHOTO, SMALL));
        expect("before either", test.after(0));
        check(test.uses(SMALL), "the stand-in is wanted while the picture is not here");
        test.images.missing.remove(SMALL);
        expect("the stand-in", test.after(500), "20 255");
        test.images.missing.remove(PHOTO);
        expect("the start", test.after(500), "20 255", "80 0");
        check(!test.uses(SMALL), "the stand-in is not wanted after the picture arrived");
        check(test.uses(PHOTO), "the picture still is");
        expect("a quarter", test.after(50), "20 191", "80 64");
        expect("the end", test.after(150), "80 255");
        expect("at rest", test.after(1000), "80 255");
        check(test.images.asked.equals(List.of(PHOTO)), "at rest only the picture is asked for");
    }

    private static void showsAtOnce() {
        var here = new ImageFadeTest(SMALL, 200);
        expect("a picture in memory", here.after(0), "80 255");
        check(here.images.asked.equals(List.of(PHOTO)) && !here.uses(SMALL), "no request for its stand-in");

        var soon = new ImageFadeTest(SMALL, 200);
        soon.images.missing.add(PHOTO);
        expect("the stand-in", soon.after(0), "20 255");
        soon.images.missing.clear();
        expect("within 50 ms", soon.after(49), "80 255");

        var still = new ImageFadeTest(SMALL, 200);
        still.images.missing.add(PHOTO);
        still.after(0);
        still.images.missing.clear();
        ValueAnimator.enabled = false;
        expect("animations off", still.after(500), "80 255");

        var plain = new ImageFadeTest(SMALL, 0);
        plain.images.missing.add(PHOTO);
        plain.after(0);
        plain.images.missing.clear();
        expect("no fade", plain.after(500), "80 255");
    }

    private static void fadesFromNothing() {
        var test = new ImageFadeTest("", 200);
        test.images.missing.add(PHOTO);
        expect("nothing to show", test.after(0));
        test.images.missing.clear();
        expect("the start", test.after(500), "80 0");
        expect("half", test.after(100), "80 128");
    }

    private static void keepsTheStandInOfAFailure() {
        var test = new ImageFadeTest(SMALL, 200);
        test.images.missing.add(PHOTO);
        test.after(0);
        expect("much later", test.after(60_000), "20 255");
        // The cache can drop the stand-in while it shows.
        test.images.missing.add(SMALL);
        expect("without the cache", test.after(100), "20 255");
        check(ImageFadeKt.standsIn(test.scene, test.image, SMALL), "the stand-in runs no handler");
        check(!ImageFadeKt.standsIn(test.scene, test.image, PHOTO), "the picture does");
    }

    /** A row that shows another item takes neither the picture nor the fade of the last one. */
    private static void startsOverForAnotherItem() {
        var test = new ImageFadeTest(SMALL, 200);
        test.images.missing.add(PHOTO);
        test.after(0);
        test.images.missing.add(SMALL);
        test.updates(OTHER);
        expect("the picture of the new item", test.after(500), "60 255");
        check(!test.uses(SMALL), "no stand-in for it");
        test.images.missing.remove(SMALL);
        expect("a late stand-in", test.after(100), "60 255");

        var fading = new ImageFadeTest(SMALL, 200);
        fading.images.missing.add(PHOTO);
        fading.after(0);
        fading.images.missing.clear();
        fading.after(500);
        fading.updates(OTHER);
        expect("another item during a fade", fading.after(50), "60 255");

        test.updates(PHOTO);
        test.images.missing.add(SMALL);
        expect("nothing of the last item", test.after(100));
        test.standIn("", 0);
        check(!test.uses(SMALL), "a stand-in that was taken away is not wanted");
    }

    /** An update gives the image another source, and the host asks for pictures before it draws. */
    private void updates(String url) {
        var row = ByteBuffer.allocate(256).order(ByteOrder.LITTLE_ENDIAN);
        row.putLong(scene.getRevision() + 1).putInt(1).put((byte) 0).putInt(1).putInt(1);
        row.putInt(0).putInt(0); // removed, renewed
        row.putInt(1).putInt(1).put((byte) SceneKt.MASK_META_STR);
        for (var text : List.of("", "", url, "")) putText(row, text);
        putText(row.put((byte) 0x2e).putFloat(200), SMALL);
        row.put((byte) 0); // no field hints
        for (int i = 0; i < 4; i++) row.putInt(0); // gestures, removed gestures, styles, reorders
        scene.applyDelta(Arrays.copyOf(row.array(), row.position()));
        SceneImageDemandKt.syncSceneImageDemands(scene, images, 1, 400, 400, node -> false, id -> false);
    }

    private static void putText(ByteBuffer row, String text) {
        byte[] bytes = text.getBytes(StandardCharsets.UTF_8);
        row.putInt(bytes.length).put(bytes);
    }

    /** A row out of view is not drawn, so the update itself has to end the need for the stand-in. */
    private static void asksForNoStandInOfTheLastItem() {
        for (float y : new float[]{0, 5000}) {
            var test = new ImageFadeTest(SMALL, 200);
            test.images.missing.addAll(Set.of(PHOTO, SMALL));
            test.updates(PHOTO);
            test.after(0);
            test.updates(PHOTO);
            check(test.images.wanted.equals(Set.of(PHOTO, SMALL)), "the wait wants " + test.images.wanted);
            test.image.setY(y);
            test.updates(OTHER);
            check(test.images.wanted.equals(Set.of(OTHER)), "another item at " + y + " wants " + test.images.wanted);
        }
    }

    /** The store reports [url], as when its picture arrives. */
    private void arrives(String url, long ms) {
        SystemClock.setUptimeMillisForTest(now += ms);
        images.missing.remove(url);
        images.ready.add(url);
        SceneImageDemandKt.takeReadyImages(scene, images, new ArrayList<>());
    }

    /** A row out of view is not drawn, so its fade is over by the time that it comes back. */
    private static void fadesWhenThePictureArrives() {
        var test = new ImageFadeTest(SMALL, 200);
        test.images.missing.add(PHOTO);
        expect("the stand-in", test.after(0), "20 255");
        test.arrives(SMALL, 100);
        test.arrives(PHOTO, 400);
        expect("back in view", test.after(5000), "80 255");

        var seen = new ImageFadeTest(SMALL, 200);
        seen.images.missing.add(PHOTO);
        seen.after(0);
        seen.arrives(PHOTO, 500);
        expect("in view", seen.after(50), "20 191", "80 64");
    }

    /** The box moves with the keyboard, and its pictures are asked for in the size that it ends with. */
    private static void asksForOneSizeWhileTheKeyboardMoves() {
        var test = new ImageFadeTest(SMALL, 200);
        test.images.missing.addAll(Set.of(PHOTO, SMALL));
        var motion = test.scene.getKeyboardMotion$main();
        motion.hold(window(0));
        motion.release();
        motion.begin(test);
        motion.hold(window(300));
        test.image.setWidth(50);
        test.image.setHeight(50);
        motion.release();
        motion.move(100);
        check(test.image.getWidth() > 50, "the box is on its way");
        test.after(16);
        check(test.images.sizes.equals(Map.of(PHOTO, "50x50", SMALL, "50x50")), "asked for " + test.images.sizes);
    }

    private static WindowSample window(float keyboard) {
        return new WindowSample(400, 800, 16, 0, 0, 0, 0, keyboard, 0);
    }

    /** An image that is mounted again in one update keeps the stand-in that shows and still fades. */
    private static void fadesAfterAMountInPlace() {
        var test = new ImageFadeTest(SMALL, 200);
        test.images.missing.add(PHOTO);
        expect("the stand-in", test.after(0), "20 255");
        test.image.setMountedAt$main(7);
        test.standIn(SMALL, 200);
        expect("after the mount", test.after(500), "20 255");
        test.images.missing.clear();
        expect("the start", test.after(500), "20 255", "80 0");
    }

    /** A shared picture waits for the image itself and leaves the fade on the screen alone. */
    private static void sharesOnlyThePicture() {
        var test = new ImageFadeTest(SMALL, 200);
        test.images.missing.add(PHOTO);
        expect("the stand-in", test.after(0), "20 255");
        boolean refused = false;
        try {
            SharePicturesKt.sharePicture(test.view, test.image, 10_000);
        } catch (IllegalStateException expected) {
            refused = true;
        }
        check(refused, "a stand-in is not shared as the picture");
        test.images.missing.clear();
        SystemClock.setUptimeMillisForTest(test.now += 500);
        SharePicturesKt.sharePicture(test.view, test.image, 10_000);
        expect("the fade starts on the screen", test.after(100), "20 255", "80 0");
    }

    public static void main(String[] args) {
        fadesOnce();
        showsAtOnce();
        fadesFromNothing();
        keepsTheStandInOfAFailure();
        startsOverForAnotherItem();
        asksForNoStandInOfTheLastItem();
        sharesOnlyThePicture();
        fadesWhenThePictureArrives();
        asksForOneSizeWhileTheKeyboardMoves();
        fadesAfterAMountInPlace();
        System.out.println("ImageFadeTest passed");
    }
}

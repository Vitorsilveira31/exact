package exact.android;

import android.content.Context;
import android.content.res.AssetManager;
import exact.android.images.AppFiles;
import exact.android.images.ImageStore;
import java.io.IOException;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.BlockingQueue;
import java.util.concurrent.LinkedBlockingQueue;
import java.util.concurrent.TimeUnit;
import kotlin.Unit;
import static exact.android.SceneKt.*;

/** Saves the elements inside a canvas of 100 by 50 at twice the size, and reads the files. */
final class CanvasCaptureTest {
    private static final int GREY = 0xFF808080, RED = 0xFFFF0000;
    private static final List<String> GRANTS = List.of("app:/tmp", "app:/data/out");

    private final SceneState scene = new SceneState();
    private final SceneNode ink = box(1, 0, 0, 0, 100, 50, GREY);
    private final SceneNode line = box(2, 1, 10, 20, 80, 2, RED);
    private final BlockingQueue<String> answers = new LinkedBlockingQueue<>();
    private final Path storage;
    private final CanvasCaptures captures;
    private final ExactCanvasView view;

    private CanvasCaptureTest(Path storage, List<String> grants) {
        this.storage = storage;
        var context = new Context();
        context.getResources().getDisplayMetrics().density = 2f;
        ink.setChildren(new int[]{2});
        scene.setRoots(new int[]{1});
        view = new ExactCanvasView(context, scene, new TextMeasurer(2, null, null),
                new ImageStore(), new ExactVectorRenderer(new AssetManager()), new ExactThemeState(),
                (revision, id, generation) -> Unit.INSTANCE, (id, y) -> Unit.INSTANCE,
                (revision, id, generation, kind, value) -> Unit.INSTANCE, () -> Unit.INSTANCE);
        var main = Thread.currentThread();
        var files = AppFiles.Companion.forApp(storage.resolve("files").toFile(), storage.resolve("cache").toFile());
        captures = new CanvasCaptures(scene, grants, () -> files, node -> view, (revision, node, generation, value) -> {
            answers.add((Thread.currentThread() == main ? "main " : "") + node + " " + generation + " " + value);
            return Unit.INSTANCE;
        });
    }

    private SceneNode box(int id, int parent, float x, float y, float width, float height, int colour) {
        var node = new SceneNode(id);
        node.setParentId(parent);
        node.setGeneration(7);
        node.setX(x);
        node.setY(y);
        node.setWidth(width);
        node.setHeight(height);
        node.setBgColor(colour);
        scene.getNodes().put(id, node);
        return node;
    }

    private record Request(String path, float... clip) {}

    private static ByteBuffer tail(Request... requests) {
        var tail = ByteBuffer.allocate(1024).order(ByteOrder.LITTLE_ENDIAN).putInt(0x45584350).putInt(requests.length);
        for (var request : requests) {
            var path = request.path.getBytes(StandardCharsets.UTF_8);
            tail.putInt(1).putInt(path.length).put(path).put((byte) (request.clip.length > 0 ? 1 : 0));
            for (float side : request.clip) tail.putFloat(side);
        }
        return tail.putInt(99).flip();
    }

    private List<String> run(Request... requests) throws InterruptedException {
        var tail = tail(requests);
        same(true, captures.read(tail), "tail");
        same(99, tail.getInt(), "the next tail");
        captures.finish(true);
        var said = new ArrayList<String>();
        for (var request : requests) said.add(answers.poll(30, TimeUnit.SECONDS));
        return said;
    }

    private void refuses(String error, Request request) throws InterruptedException {
        var answer = run(request).get(0);
        var lines = answer.split("\n", 5);
        same("1 7 0 0 " + error + " " + request.path, String.join(" ", lines[0], lines[1], lines[2], lines[4]), error);
        if (lines[3].isEmpty()) throw new AssertionError(error + " needs a sentence");
    }

    private int[] picture(String name) throws IOException {
        var file = ByteBuffer.wrap(Files.readAllBytes(storage.resolve("cache/tmp/" + name)));
        var words = new int[file.remaining() / 4];
        file.asIntBuffer().get(words);
        return words;
    }

    private static void same(Object expected, Object actual, String label) {
        if (!expected.equals(actual)) throw new AssertionError(label + ": expected <" + expected + ">, got <" + actual + ">");
    }

    private void refusedScene() {
        var request = new Request("app:/tmp/refused.png");
        scene.setVideoTailHook(buf -> { captures.read(buf); return Unit.INSTANCE; });
        var delta = SceneDecodingTestsKt.emptyScene().put(12, (byte) 0).put(tail(request));
        try {
            scene.applyDelta(SceneDecodingTestsKt.bytes(delta));
            throw new AssertionError("unexpected bytes after capture");
        } catch (IllegalStateException expected) {
            same("trailing 4 unconsumed delta bytes", expected.getMessage(), "later tail refused");
            captures.finish(false);
        }
        for (var invalid : List.of(tail(request).putInt(4, -1), tail(request).putInt(12, 2048),
                tail(request).put(16 + request.path.length(), (byte) 4))) {
            try {
                captures.read(invalid);
                throw new AssertionError("bad capture accepted");
            } catch (IllegalStateException expected) {
                captures.finish(false);
            }
        }
    }

    /** Close while the first write waits for storage and the second is queued. */
    private void teardown() throws Exception {
        var started = new LinkedBlockingQueue<Thread>();
        var release = new java.util.concurrent.CountDownLatch(1);
        var pending = new CanvasCaptures(scene, GRANTS, () -> {
            started.add(Thread.currentThread());
            try {
                release.await(30, TimeUnit.SECONDS);
            } catch (InterruptedException stopped) {
                Thread.currentThread().interrupt();
            }
            return AppFiles.Companion.forApp(storage.toFile(), storage.toFile());
        }, node -> view, (rev, id, gen, value) -> { answers.add(value); return Unit.INSTANCE; });
        pending.read(tail(new Request("app:/tmp/first"), new Request("app:/tmp/second")));
        pending.finish(true);
        var writer = started.poll(30, TimeUnit.SECONDS);
        pending.close();
        release.countDown();
        writer.join(30000);
        same(false, writer.isAlive(), "writer stopped");
        same(true, answers.isEmpty(), "no late answer");
    }

    private void share() {
        // A share includes the target's paint, unlike a canvas capture. Its origin is local.
        view.setSizeForTest(200, 80);
        var whole = SharePicturesKt.sharePicture(view, ink, 200 * 100);
        same(GREY, whole.getPixel(0, 0), "the card's own background");
        same(RED, whole.getPixel(20, 40), "the line on the card");
        var child = SharePicturesKt.sharePicture(view, line, 640);
        same(160, child.getWidth(), "only the line");
        same(4, child.getHeight(), "only the line");
        same(RED, child.getPixel(0, 0), "no surrounding grey");
        for (var reason : List.of("covered", "offscreen", "unpainted", "too large")) {
            ink.setFlags(reason.equals("covered") ? FLAG_COVERED : 0);
            line.setY(reason.equals("offscreen") ? 44 : 20);
            line.setKind(reason.equals("unpainted") ? KIND_VIDEO : KIND_BOX);
            try {
                SharePicturesKt.sharePicture(view, line, reason.equals("too large") ? 639 : 640);
                throw new AssertionError("shared a picture that was " + reason);
            } catch (IllegalStateException expected) {
                // Refuse the picture before the host can offer the share.
            }
        }
    }

    private void saves() throws Exception {
        ink.setOpacity(0.4f);
        var whole = "app:/tmp/a/whole.png";
        var part = "app:/tmp/part.png";
        same(List.of("1 7 200\n100\n\n\n" + whole, "1 7 22\n4\n\n\n" + part),
                run(new Request(whole), new Request(part, 9, 20, 11, 2)), "answers in order");
        var pixels = picture("a/whole.png");
        same(2 + 200 * 100, pixels.length, "size");
        for (int y = 0; y < 100; y++) {
            for (int x = 0; x < 200; x++) {
                boolean red = x >= 20 && x < 180 && y >= 40 && y < 44;
                same(red ? RED : 0, pixels[2 + y * 200 + x], "pixel " + x + "," + y);
            }
        }
        var clipped = picture("part.png");
        same(0, clipped[2 + 1], "left of the line");
        same(RED, clipped[2 + 2], "the line");
        line.setFlags(FLAG_COVERED);
        run(new Request(part, 9, 20, 11, 2));
        same(0, picture("part.png")[2 + 2], "covered child");
        line.setFlags(0);
        // The next picture replaces the file.
        line.setBgColor(GREY);
        run(new Request(part, 9, 20, 11, 2));
        same(GREY, picture("part.png")[2 + 2], "replaced");
    }

    private void refuses() throws Exception {
        refuses("NotAllowedError", new Request("app:/data/out.png"));
        refuses("NotAllowedError", new Request("app:/data/outside.png"));
        refuses("NotAllowedError", new Request("app:/tmp/../../files/out.png"));
        refuses("IndexSizeError", new Request("app:/tmp/out.png", 90, 0, 20, 10));
        refuses("IndexSizeError", new Request("app:/tmp/out.png", 0, 0, Float.NaN, 10));
        var before = picture("part.png");
        var drawn = new Request("app:/tmp/part.png");
        captures.read(tail(drawn).put(16 + drawn.path.length(), (byte) 2));
        captures.finish(true);
        var answer = answers.poll(30, TimeUnit.SECONDS);
        same(true, answer.startsWith("1 7 0\n0\nNotSupportedError\n"), "a canvas with a surface: " + answer);
        same(true, java.util.Arrays.equals(before, picture("part.png")), "the earlier file stays");
        line.setKind(KIND_VIDEO);
        refuses("NotSupportedError", new Request("app:/tmp/out.png"));
        line.setKind(KIND_BOX);
        ink.setHeight(0);
        refuses("InvalidStateError", new Request("app:/tmp/out.png"));
        try (var all = Files.walk(storage)) {
            var names = all.filter(Files::isRegularFile).map(p -> storage.relativize(p).toString()).sorted().toList();
            same(List.of("cache/tmp/a/whole.png", "cache/tmp/part.png", "files/data/out"), names, "no other file");
        }
    }

    public static void main(String[] args) throws Exception {
        same(Integer.parseInt(args[0]), CanvasCaptureKt.CAPTURE_EVENT, "the capture event");
        var storage = Files.createTempDirectory("exact-canvas-capture");
        try {
            Files.createDirectories(storage.resolve("cache"));
            var test = new CanvasCaptureTest(storage, GRANTS);
            var root = new CanvasCaptureTest(storage, List.of("app:"));
            var tmp = "app:/tmp/part.png";
            same(List.of("1 7 200\n100\n\n\n" + tmp), root.run(new Request(tmp)), "root grant");
            root.captures.close();
            test.share();
            test.refusedScene();
            test.saves();
            test.teardown();
            var file = "app:/data/out";
            same(List.of("1 7 200\n100\n\n\n" + file), test.run(new Request(file)), "grant on one file");
            test.refuses();
            test.captures.close();
        } finally {
            try (var all = Files.walk(storage)) {
                all.sorted(java.util.Comparator.reverseOrder()).forEach(path -> path.toFile().delete());
            }
        }
        System.out.println("CanvasCaptureTest passed");
    }
}

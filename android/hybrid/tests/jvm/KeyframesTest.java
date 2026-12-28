package exact.android;

import android.content.Context;
import android.content.res.AssetManager;
import android.graphics.Canvas;
import android.graphics.drawable.GradientDrawable;
import android.os.SystemClock;
import android.view.Choreographer;
import android.view.View;
import android.view.accessibility.AccessibilityNodeInfo.AccessibilityAction;
import exact.android.images.ImageStore;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import kotlin.Unit;
import static exact.android.SceneKt.*;

/** The canvas around the shared player: when keyframes start, what they draw and when frames stop. */
final class KeyframesTest {
    private final SceneState scene = new SceneState();
    private final SceneNode page = new SceneNode(1);
    private final SceneNode box = new SceneNode(2);
    private final Context context = new Context();
    private final ExactCanvasView canvas;
    private final CanvasAccessibility heard;
    /** How often the canvas asked its host for the images and other overlays. */
    private int asked;

    private KeyframesTest() {
        context.getResources().getDisplayMetrics().density = 1f;
        page.setWidth(400);
        page.setHeight(700);
        page.setChildren(new int[]{2});
        box.setParentId(1);
        box.setFlags(FLAG_PRESSABLE);
        box.setWidth(200);
        box.setHeight(80);
        box.setBgColor(0xFF808080);
        box.setOpacity(0);
        scene.getNodes().put(1, page);
        scene.getNodes().put(2, box);
        scene.setRoots(new int[]{1});
        scene.getImageNodesByUrl().put("https://images.example.test/slow.png", new java.util.HashSet<>(List.of(3)));
        canvas = canvas();
        heard = (CanvasAccessibility) canvas.getAccessibilityNodeProvider();
        KeyframesNative.played.clear();
        Native.style = null;
        Native.active = true;
    }

    private ExactCanvasView canvas() {
        var made = new ExactCanvasView(context, scene, new TextMeasurer(1, null, null),
                new ImageStore(), new ExactVectorRenderer(new AssetManager()), new ExactThemeState(),
                (revision, id, generation) -> Unit.INSTANCE, (id, y) -> Unit.INSTANCE,
                (rev, id, gen, kind, value) -> Unit.INSTANCE, () -> { asked++; return Unit.INSTANCE; });
        made.setSizeForTest(400, 700);
        return made;
    }

    /** The row that Rust writes for a box at rest with keyframes, or without them. */
    private void row(String wire) {
        var text = wire.getBytes(StandardCharsets.UTF_8);
        var row = ByteBuffer.allocate(96 + text.length).order(ByteOrder.LITTLE_ENDIAN);
        row.putInt(0x4e544f4d).putInt(1).putInt(2).putInt(0).putInt(0).putInt(0);
        row.putFloat(0).putFloat(0).putFloat(1).putFloat(1);
        row.putInt(wire.isEmpty() ? 0 : 128 | 16 | 32 | 256).put(new byte[24]);
        if (!wire.isEmpty()) row.putFloat(0).putFloat(0).putFloat(0).putInt(text.length).put(text);
        CanvasMotionKt.readMotion(scene, row.flip());
        check(!row.hasRemaining(), "the row left bytes unread");
        SceneMetadataKt.rebuildGestureAncestors(scene);
        update();
    }

    private void update() {
        scene.setGesturesVersion(scene.getGesturesVersion() + 1);
        canvas.onSceneUpdated();
    }

    private static void check(boolean ok, String why) {
        if (!ok) throw new AssertionError(why);
    }

    private static void played(String... rows) {
        check(KeyframesNative.played.equals(List.of(rows)), "played " + KeyframesNative.played);
    }

    private boolean pressable() {
        return CanvasPointerKt.hitTest(canvas, 100, 40, 0, false).getPressableId() == 2;
    }

    private void drawsTheSampleOverTheRestingStyles() {
        check(!pressable(), "a box at zero opacity took a press");
        Native.style = new double[]{0, 24, 1, 0, 0.5, Double.NaN, 0, 0, 1};
        row("enter");
        played("4294967298 enter false");
        var shown = canvas.gestureTransform$main(2);
        check(shown.getTy() == 24 && shown.getOpacityOverride() == 0.5f, "lost the sample");
        check(pressable(), "a box that keyframes show took no press");
        var draw = new Canvas() {
            @Override public boolean isHardwareAccelerated() { return false; }
        };
        canvas.draw(draw);
        check(draw.ops.stream().anyMatch(op -> op.op.equals("saveLayerAlpha") && op.alpha == 128), "missing fade");
        Choreographer.tick();
        played("4294967298 enter false");
        row("");
        check(canvas.gestureTransform$main(2) == null && !pressable(), "a stopped animation still shows");
    }

    private List<Integer> fills() {
        var draw = new Canvas() {
            @Override public void drawRenderNode(android.graphics.RenderNode node) {
                ops.addAll(node.recorded.ops);
            }
        };
        canvas.draw(draw);
        return draw.ops.stream().map(op -> op.color).filter(color -> color >>> 24 == 0xFF).toList();
    }

    private void paintsTheFillOverTheRestingOne() {
        var under = new SceneNode(4);
        under.setParentId(1);
        under.setFlags(FLAG_PRESSABLE);
        under.setX(50);
        under.setWidth(200);
        under.setHeight(80);
        under.setBgColor(0xFF00FF00);
        scene.getNodes().put(4, under);
        page.setChildren(new int[]{4, 2});
        // A container can keep a hardware display list across frames.
        var child = new SceneNode(5);
        child.setParentId(2);
        child.setWidth(20);
        child.setHeight(20);
        scene.getNodes().put(5, child);
        box.setChildren(new int[]{5});
        box.setOpacity(1);
        row("flash");
        for (int fill : new int[]{0xFFFF0000, 0xFF800080, 0xFF0000FF}) {
            KeyframesNative.fill = fill;
            Choreographer.tick();
            check(fills().containsAll(List.of(0xFF00FF00, fill)) && !fills().contains(0xFF808080), "painted " + fills());
            check(box.getBgColor() == 0xFF808080, "drawing changed the resting fill");
            check(pressable(), "the box underneath took the press");
        }
        // The scheme changes the resting fill under keyframes that have ended.
        Native.active = false;
        Choreographer.tick();
        KeyframesNative.fill = null;
        box.setBgColor(0xFF202020);
        update();
        check(fills().contains(0xFF202020), "an ended animation keeps the old fill");
        KeyframesNative.fill = 0xFFFF0000;
        row("");
        check(fills().contains(0xFF202020) && !fills().contains(0xFFFF0000), "a stopped animation still paints");
        KeyframesNative.fill = null;
    }

    private void paintsTheEditor() {
        box.setOpacity(1);
        box.setKind(KIND_FIELD);
        scene.getEditableIds().add(2);
        var root = new FieldScrollLayout(context);
        var host = new ExactFieldHost(context, "test", root, scene, canvas, () -> true, null,
                (i, r, g, v, s, done) -> {}, (i, r, g, v, s, done) -> {},
                (i, r, g, focus) -> Unit.INSTANCE, () -> false);
        var edit = new GrowingEditText(context);
        root.addView(edit, new android.widget.FrameLayout.LayoutParams(0, 0));
        var binding = host.new FieldBinding(2, edit, null);
        binding.setGeneration(box.getGeneration());
        binding.fieldHints = 0;
        host.bindings.put(2, binding);
        host.sync(false);
        var background = (GradientDrawable) edit.getBackground();
        row("flash");
        for (int fill : new int[]{0xFFFF0000, 0xFF800080, 0xFF0000FF, 0}) {
            KeyframesNative.fill = fill;
            Choreographer.tick();
            check(background.color == fill, "editor painted " + Integer.toHexString(background.color));
            host.sync(false);
            check(edit.getBackground() == background && background.color == fill, "a sync lost the editor's fill");
        }
        KeyframesNative.fill = null;
        row("");
        host.sync(false);
        check(((GradientDrawable) edit.getBackground()).color == 0xFF808080, "editor kept the animation");
    }

    private void asksForFramesOnlyWhileShown() {
        page.setFlags(FLAG_COVERED);
        row("spin");
        check(KeyframesNative.played.isEmpty() && !Choreographer.hasPending(), "played on a covered page");
        page.setFlags(0);
        update();
        played("4294967298 spin false");
        Choreographer.tick();
        check(Choreographer.hasPending(), "an endless animation stopped");

        canvas.setWindowVisibilityForTest(View.INVISIBLE);
        Choreographer.tick();
        check(!Choreographer.hasPending(), "frames behind another app");
        canvas.setWindowVisibilityForTest(View.VISIBLE);
        check(Choreographer.hasPending(), "the animation did not go on");
        played("4294967298 spin false");

        Native.active = false;
        Choreographer.tick();
        check(!Choreographer.hasPending(), "a finished animation still asks for frames");
    }

    private void startsAgainWhenAnimatorsReturn() {
        android.animation.ValueAnimator.enabled = false;
        Native.active = false;
        row("spin");
        android.animation.ValueAnimator.enabled = true;
        played("4294967298 spin true");
        canvas.setWindowVisibilityForTest(View.INVISIBLE);
        canvas.setWindowVisibilityForTest(View.VISIBLE);
        played("4294967298 spin true", "4294967298 spin false");
        update();
        played("4294967298 spin true", "4294967298 spin false");
    }

    /** From API 33 the platform tells of the change, also while the app stays in view. */
    private void startsAgainInView() {
        android.animation.ValueAnimator.changeForTest(false);
        Native.active = false;
        row("spin");
        played("4294967298 spin true");
        Native.active = true;
        android.animation.ValueAnimator.changeForTest(true);
        played("4294967298 spin true", "4294967298 spin false");
        check(Choreographer.hasPending(), "the animation asked for no frame");
        row("");
        android.animation.ValueAnimator.changeForTest(false);
        android.animation.ValueAnimator.changeForTest(true);
        played("4294967298 spin true", "4294967298 spin false");
    }

    /** Keyframes on a drag show each new sample, though they ask for no frame. */
    private void followsADrag() {
        Native.active = false;
        movesTo(8);
        row("drag");
        played("4294967298 drag false");
        check(!Choreographer.hasPending(), "a box on a drag asked for frames");
        movesTo(40);
        update();
        check(canvas.gestureTransform$main(2).getTy() == 40, "the box did not follow the drag");
        played("4294967298 drag false");
        // Back on the clock, a list that has ended is sampled no more.
        row("enter");
        movesTo(64);
        update();
        check(canvas.gestureTransform$main(2).getTy() == 40, "keyframes at rest were sampled again");
    }

    /** With system animations off, a drag moves the box without sending its keyframes again. */
    private void followsADragWithAnimatorsOff() {
        android.animation.ValueAnimator.enabled = false;
        Native.active = false;
        movesTo(8);
        row("drag");
        for (double y : new double[]{16, 40}) {
            movesTo(y);
            update();
            check(canvas.gestureTransform$main(2).getTy() == y, "the box did not follow the drag");
        }
        played("4294967298 drag true");
        android.animation.ValueAnimator.enabled = true;
    }

    private void movesTo(double y) {
        Native.style = new double[]{0, y, 1, 0, 0, Double.NaN, 0, 0, 1};
    }

    /** `aria-actions` offers a button only while keyframes draw it. */
    private void offersOnlyADrawnButton() {
        context.getAccessibilityManagerForTest().setEnabledForTest(true);
        box.setOpacity(1);
        box.setLabel("Clear");
        var owner = new SceneNode(4);
        owner.setParentId(1);
        owner.setKind(KIND_TEXT);
        owner.setText("2 boxes");
        owner.setY(100);
        owner.setWidth(200);
        owner.setHeight(40);
        scene.getNodes().put(4, owner);
        page.setChildren(new int[]{2, 4});
        var actions = ByteBuffer.allocate(9).order(ByteOrder.LITTLE_ENDIAN).put((byte) 0x23).putInt(1).putInt(2);
        ElementActionsKt.readElementActions(scene, owner, actions.flip());
        draws(0.5);
        row("leave");
        var offered = labelled();
        check(offered.size() == 1, "a button in view was not offered");
        draws(0);
        Choreographer.tick();
        check(!heard.performAction(4, offered.get(0).getId(), null), "an action pressed a button that keyframes hide");
        check(labelled().isEmpty(), "a button that keyframes hide was offered");
    }

    private List<AccessibilityAction> labelled() {
        return heard.createAccessibilityNodeInfo(4).getActionList().stream().filter(a -> a.getLabel() != null).toList();
    }

    /** Touch and TalkBack find the box while keyframes draw it, whatever its resting opacity. */
    private void isFoundOnlyWhileDrawn(float resting) {
        long start = SystemClock.uptimeMillis();
        context.getAccessibilityManagerForTest().setEnabledForTest(true);
        box.setOpacity(resting);
        box.setText("Hello");
        box.setFlags(FLAG_PRESSABLE | FLAG_AX_LIVE_POLITE);
        var under = new SceneNode(3);
        under.setParentId(1);
        under.setFlags(FLAG_PRESSABLE);
        under.setWidth(200);
        under.setHeight(80);
        scene.getNodes().put(3, under);
        page.setChildren(new int[]{3, 2});
        draws(0);
        row("enter");
        check(!found(), "a box that keyframes hide was found");
        check(heard.exposedVirtualIds().contains(3), "a hidden box covers the one under it");
        int before = contentChanges();
        draws(0.5);
        Choreographer.tick();
        check(found(), "a box that keyframes show was not found");
        check(contentChanges() > before, "no service heard of the box");
        before = contentChanges();
        Choreographer.tick();
        check(contentChanges() == before, "a box in view sent an event");
        SystemClock.setUptimeMillisForTest(start);
    }

    /** The events until now, with those that waited for the end of an interval. */
    private int contentChanges() {
        do {
            SystemClock.setUptimeMillisForTest(SystemClock.uptimeMillis() + CanvasAccessibility.EVENT_INTERVAL_MS);
            var waiting = List.copyOf(canvas.waitingForTest);
            canvas.waitingForTest.clear();
            waiting.forEach(Runnable::run);
        } while (!canvas.waitingForTest.isEmpty());
        return canvas.contentChangesForTest;
    }

    /** Images under a clear box load from the revision that starts its fade until the fade ends. */
    private void countsAsShownOnlyWhileItFades() {
        mountsAFade();
        box.setOpacity(0);
        check(counts(canvas), "a fade that starts now was not counted");
        draws(0.5);
        update();
        check(counts(canvas), "a running fade was not counted");
        check(asked == 0, "a running fade asked for images");
        draws(0);
        Native.active = false;
        Choreographer.tick();
        check(!counts(canvas), "an ended fade still counts");
        check(asked == 1, "no revision follows, and the end of the fade asked " + asked + " times");
        // Other motion of the hidden box shows nothing.
        Native.active = true;
        box.setMotion$main(timed(12));
        check(!counts(canvas), "a hidden box that moves was counted");
        update();
        check(!counts(canvas), "a hidden box that is moving was counted");
        check(asked == 1, "a hidden box that moves asked for images");
    }

    private void endsAFadeAtOnceWithAnimatorsOff() {
        android.animation.ValueAnimator.enabled = false;
        Native.active = false;
        mountsAFade();
        box.setOpacity(0);
        draws(0);
        update();
        check(!counts(canvas) && asked == 1, "a fade without animation left its images loading");
        android.animation.ValueAnimator.enabled = true;
    }

    /** The page plays the transitions of a dialog too, but only the dialog's canvas plays its keyframes. */
    private void countsInsideADialog() {
        box.setFlags(FLAG_PRESSABLE | FLAG_DIALOG_ROOT);
        var sheet = canvas();
        sheet.setRenderRootOverride(2);
        draws(0.5);
        row("leave");
        sheet.onSceneUpdated();
        check(counts(sheet), "keyframes in a dialog were not counted");
        draws(0);
        Native.active = false;
        Choreographer.tick();
        check(counts(canvas) && !counts(sheet), "the dialog's canvas knows when its keyframes end");
        check(asked == 1, "the dialog's canvas asked " + asked + " times");
    }

    private void endsADialogFadeDuringPublication() {
        box.setFlags(FLAG_PRESSABLE | FLAG_DIALOG_ROOT);
        var sheet = canvas();
        sheet.setRenderRootOverride(2);
        mountsAFade();
        sheet.onSceneUpdated();
        box.setOpacity(0);
        draws(0.5);
        update();
        sheet.onSceneUpdated();
        check(counts(sheet), "the dialog lost a running fade");
        draws(0);
        Native.active = false;
        kotlin.jvm.functions.Function0<Unit> skip = () -> Unit.INSTANCE;
        OwnerGateKt.publishAppliedScene(false, false, false, false, skip, skip,
                () -> {
                    check(!counts(sheet), "images saw the previous frame of the dialog fade");
                    return Unit.INSTANCE;
                }, skip,
                () -> {
                    update();
                    return Unit.INSTANCE;
                },
                () -> {
                    sheet.onSceneUpdated();
                    return Unit.INSTANCE;
                },
                skip, skip, skip, skip, skip);
    }

    private void countsABoxThatItsGestureFades() {
        box.setGestureSpec("photo-transform()");
        scene.getGestureNodeIds().add(2);
        mountsAFade();
        box.setOpacity(0);
        check(counts(canvas), "a gesture's fade was not counted");
        update();
        check(counts(canvas), "a gesture's running fade was not counted");
    }

    private void mountsAFade() {
        box.setOpacity(1);
        box.setMotion$main(timed(0));
        scene.getMotionIds$main().add(2);
        draws(1);
        update();
        asked = 0;
    }

    private boolean counts(ExactCanvasView on) {
        return on.getGestures$main().showsClear$main(box);
    }

    private static CanvasMotion timed(float x) {
        var timing = new CanvasTiming(0, 1f, 0f, 0f, 0f, 0f, 0f);
        return new CanvasMotion(0, 0, 0, x, 0f, 1f, null, timing, null, 0f, 0f, 0, null, 0f, 1f, null);
    }

    private void draws(double opacity) {
        Native.style = new double[]{0, 0, 1, 0, opacity, Double.NaN, 0, 0, 1};
    }

    private boolean found() {
        boolean pressable = pressable();
        check(heard.exposedVirtualIds().contains(2) == pressable, "the list of elements and touch disagree");
        check((heard.getVirtualViewAt(100, 40) == 2) == pressable, "TalkBack's touch and a press disagree");
        var text = new StringBuilder();
        scene.descendantText(page, text, false, false, canvas::restingTransform$main, null);
        check(text.toString().equals(pressable ? "Hello" : ""), "the text around it has " + text);
        check(LiveRegionTracker.Companion.hasNestedLiveBoundary(scene, page, canvas::restingTransform$main) == pressable,
                "a live region around it disagrees");
        return pressable;
    }

    static void run() {
        new KeyframesTest().drawsTheSampleOverTheRestingStyles();
        new KeyframesTest().asksForFramesOnlyWhileShown();
        new KeyframesTest().paintsTheFillOverTheRestingOne();
        new KeyframesTest().paintsTheEditor();
        new KeyframesTest().startsAgainWhenAnimatorsReturn();
        SdkLevel.at(33, () -> new KeyframesTest().startsAgainInView());
        new KeyframesTest().followsADrag();
        new KeyframesTest().followsADragWithAnimatorsOff();
        new KeyframesTest().offersOnlyADrawnButton();
        new KeyframesTest().countsAsShownOnlyWhileItFades();
        new KeyframesTest().endsAFadeAtOnceWithAnimatorsOff();
        new KeyframesTest().endsADialogFadeDuringPublication();
        new KeyframesTest().countsInsideADialog();
        new KeyframesTest().countsABoxThatItsGestureFades();
        new KeyframesTest().isFoundOnlyWhileDrawn(0);
        new KeyframesTest().isFoundOnlyWhileDrawn(1);
        Native.style = null;
        Native.active = false;
        System.out.println("KeyframesTest passed");
    }
}

final class KeyframesNative {
    static final List<String> played = new ArrayList<>();

    /** 0 for a broken row, 1 for keyframes on the clock and 2 for those on a drag. */
    static int play(long handle, long node, String wire, double now, boolean still) {
        if (!wire.isEmpty()) played.add(node + " " + wire + " " + still);
        return wire.startsWith("drag") ? 2 : 1;
    }

    /** The colour of the frame, or null without one. */
    static Integer fill;

    static int fill(long handle, long node, int resting) {
        return fill == null ? resting : fill;
    }
}

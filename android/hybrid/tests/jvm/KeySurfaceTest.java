package exact.android;

import android.content.Context;
import android.content.res.AssetManager;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputConnection;
import android.view.inputmethod.InputMethodManager;
import exact.android.images.ImageStore;
import java.nio.ByteBuffer;
import java.util.ArrayList;
import java.util.List;
import kotlin.Unit;
import static android.view.KeyEvent.*;
import static exact.android.SceneKt.*;

/** A canvas that opens the software keyboard, and a box, on the production canvas view. */
final class KeySurfaceTest {
    private static final int KEYS = FLAG_FOCUSABLE | 1 << 14;
    private static final int OPENS = 1 << 8;

    private final InputMethodManager manager = new InputMethodManager();
    private final List<String> heard = new ArrayList<>();
    private final List<Integer> pressed = new ArrayList<>();
    private final SceneState scene = new SceneState();
    private final ExactCanvasView canvas;
    private boolean kinds;

    private KeySurfaceTest() {
        var context = new Context();
        context.services.put(InputMethodManager.class, manager);
        node(1, 0).setChildren(new int[]{2, 3});
        node(2, KEYS | OPENS).setParentId(1);
        node(3, KEYS).setParentId(1);
        scene.setRoots(new int[]{1});
        canvas = new ExactCanvasView(context, scene, new TextMeasurer(1, null, null),
                new ImageStore(), new ExactVectorRenderer(new AssetManager()), new ExactThemeState(),
                (revision, id, generation) -> {
                    pressed.add(id);
                    return Unit.INSTANCE;
                }, (id, y) -> Unit.INSTANCE,
                (revision, id, generation, kind, value) -> {
                    heard.add((kinds ? kind + ": " : "") + id + " " + value.replace('\n', '|'));
                    return Unit.INSTANCE;
                }, () -> Unit.INSTANCE);
        canvas.setSizeForTest(400, 200);
    }

    private SceneNode node(int id, int flags) {
        var node = new SceneNode(id);
        node.setKind(KIND_BOX);
        node.setFlags(flags);
        node.setY(id == 3 ? 100 : 0);
        node.setWidth(400);
        node.setHeight(id == 1 ? 200 : 100);
        scene.getNodes().put(id, node);
        return node;
    }

    /** A drawn button of 20 dp. */
    private SceneNode button(int id, int flags) {
        var button = node(id, FLAG_PRESSABLE | flags);
        button.setKind(KIND_PRESSABLE);
        button.setBgColor(-1);
        button.setLabel("Button " + id);
        button.setY(id * 20);
        button.setHeight(20);
        button.setParentId(1);
        return button;
    }

    private void update(int... children) {
        scene.getNodes().get(1).setChildren(children);
        scene.setRevision(1);
        scene.setAxTopologyChanged(true);
        canvas.onSceneUpdated();
    }

    private List<View> stops() {
        var stops = new ArrayList<View>();
        canvas.addFocusables(stops, View.FOCUS_FORWARD, View.FOCUSABLES_ALL);
        return stops;
    }

    private boolean press(int key, int repeat, int meta) {
        return canvas.dispatchKeyEvent(new KeyEvent(ACTION_DOWN, key, repeat, meta));
    }

    private void expect(String... keys) {
        if (!heard.equals(List.of(keys))) throw new AssertionError("heard " + heard + ", expected " + List.of(keys));
        heard.clear();
    }

    private static void check(boolean holds, String what) {
        if (!holds) throw new AssertionError(what);
    }

    private static void hardwareKeys() {
        var test = new KeySurfaceTest();
        check(!test.press(KEYCODE_A, 0, 0), "a key with no focused element");
        KeySurfaceKt.focusKeys(test.canvas, 3);
        check(!test.manager.openForTest, "a box opened the keyboard");
        check(test.press(KEYCODE_A + 2, 0, META_CTRL_ON), "Ctrl+C went on to the system");
        check(test.press(KEYCODE_A, 0, META_SHIFT_ON), "Shift+A went on to the system");
        test.expect("3 Control+c|KeyC|false|false", "3 Shift+A|KeyA|false|false");
        // A new press releases the held A with the current modifiers.
        check(test.press(KEYCODE_A, 0, META_CAPS_LOCK_ON | META_NUM_LOCK_ON), "a key with lock keys");
        test.expect("3 CapsLock+NumLock+A|KeyA|false|false|up", "3 CapsLock+NumLock+A|KeyA|false|false");
        for (int repeat = 0; repeat < 3; repeat++) test.press(KEYCODE_DEL, repeat, 0);
        test.expect("3 Backspace|Backspace|false|false", "3 Backspace|Backspace|true|false",
                "3 Backspace|Backspace|true|false");
        check(!test.press(KEYCODE_VOLUME_UP, 0, 0) && !test.press(KEYCODE_BACK, 0, 0), "a system key was taken");
        test.expect();
    }

    private static void softwareKeys() {
        var test = new KeySurfaceTest();
        KeySurfaceKt.focusKeys(test.canvas, 2);
        check(test.manager.openForTest, "the keyboard is closed");
        var info = new EditorInfo();
        InputConnection keyboard = test.canvas.onCreateInputConnection(info);
        check(info.inputType == 0, "the connection composes");
        keyboard.deleteSurroundingText(1, 0);
        test.expect("2 Backspace||false|false", "2 Backspace||false|false|up");
        for (char letter : "abcab".toCharArray()) {
            // Keyboards mix the two ways to send a character.
            if (letter == 'b') keyboard.sendKeyEvent(new KeyEvent(ACTION_DOWN, KEYCODE_A + 1));
            else keyboard.commitText(String.valueOf(letter), 1);
        }
        test.expect("2 a||false|false", "2 a||false|false|up", "2 b||false|false", "2 b||false|false|up",
                "2 c||false|false", "2 c||false|false|up", "2 a||false|false", "2 a||false|false|up",
                "2 b||false|false", "2 b||false|false|up");

        test.scene.getNodes().get(2).setFlags(KEYS);
        test.canvas.onSceneUpdated();
        check(!test.manager.openForTest && test.canvas.onCreateInputConnection(info) == null, "the keyboard is open");
        test.press(KEYCODE_A, 0, 0);
        test.expect("2 a|KeyA|false|false");

        test.canvas.setFocusedForTest(false);
        keyboard.commitText("x", 1);
        check(!test.press(KEYCODE_A, 0, 0), "a key for another view");
        test.expect();
    }

    private static void focusAndBlur() {
        var test = new KeySurfaceTest();
        KeySurfaceKt.commandKeys(test.canvas, 2, false);
        KeySurfaceKt.commandKeys(test.canvas, 3, true);
        test.press(KEYCODE_A, 0, 0);
        test.expect("2 a|KeyA|false|false");
        KeySurfaceKt.commandKeys(test.canvas, 0, true);
        check(!test.manager.openForTest, "blur() left the keyboard open");
        check(!test.press(KEYCODE_A, 0, 0), "a key after blur()");
        test.expect();
    }

    /** A canvas and a box that hear `focus` (4) and `blur` (5) beside their keys. */
    private static KeySurfaceTest listening() {
        var test = new KeySurfaceTest();
        test.kinds = true;
        for (int id : new int[]{2, 3}) {
            var node = test.scene.getNodes().get(id);
            node.setGeneration(id + 5);
            node.setFlags(node.getFlags() | FLAG_FIELD_FOCUS | FLAG_FIELD_BLUR);
        }
        return test;
    }

    private static void touch(KeySurfaceTest test, float y) {
        for (int action : new int[]{MotionEvent.ACTION_DOWN, MotionEvent.ACTION_UP}) {
            var touch = MotionEvent.obtain(1L, 1L, action, 50, y, 0);
            test.canvas.dispatchTouchEvent(touch);
            touch.recycle();
        }
    }

    private static void eachMoveIsOneBlurAndOneFocus() {
        var test = listening();
        KeySurfaceKt.commandKeys(test.canvas, 2, false);
        test.expect("4: 2 ");
        KeySurfaceKt.commandKeys(test.canvas, 2, false);
        touch(test, 50);
        test.canvas.onSceneUpdated();
        test.expect();
        touch(test, 300);
        test.expect("5: 2 3 8", "4: 3 2 7");
        KeySurfaceKt.commandKeys(test.canvas, 2, true);
        test.expect();
        KeySurfaceKt.commandKeys(test.canvas, 3, true);
        KeySurfaceKt.commandKeys(test.canvas, 0, true);
        test.expect("5: 3 ");
        KeySurfaceKt.commandKeys(test.canvas, 2, false);
        test.canvas.setFocusedForTest(false);
        test.expect("4: 2 ", "5: 2 ");
        KeySurfaceKt.commandKeys(test.canvas, 3, false);
        test.scene.getNodes().get(3).setInert(true);
        test.update(2, 3);
        test.expect("4: 3 ", "5: 3 ");
    }

    /** Shows node 3 as a new element with `autofocus`, whose generation was [previous]. */
    private void arrives(Integer previous) {
        var node = scene.getNodes().get(3);
        node.scrollFlags = 16;
        scene.noteKeys$main(node, previous);
        canvas.onSceneUpdated();
    }

    private static void autofocusGivesANewElementTheKeysOnce() {
        var test = listening();
        test.arrives(null);
        test.expect("4: 3 ");
        test.arrives(8);
        test.expect();
        KeySurfaceKt.commandKeys(test.canvas, 2, false);
        test.expect("5: 3 2 7", "4: 2 3 8");
        // The person types in another element already.
        test.arrives(7);
        test.expect();
        KeySurfaceKt.commandKeys(test.canvas, 0, true);
        test.expect("5: 2 ");
        KeySurfaceKt.autofocusKeys(test.canvas, 1);
        test.expect("4: 3 ");
    }

    /** The view asks for the focus again after it lost it without a callback. */
    private static void aRefusedFocusEndsTheOldOne() {
        var test = listening();
        KeySurfaceKt.commandKeys(test.canvas, 2, false);
        test.expect("4: 2 ");
        test.canvas.refusesFocusForTest = true;
        test.canvas.requestFocus();
        check(!KeySurfaceKt.focusKeys(test.canvas, 3), "a refused focus");
        test.expect("5: 2 ");
        check(!test.press(KEYCODE_A, 0, 0), "a key after a refused focus");
        test.canvas.refusesFocusForTest = false;
        KeySurfaceKt.commandKeys(test.canvas, 2, false);
        test.expect("4: 2 ");
    }

    private static void autofocusWaitsForNoCoveredSurface() {
        var test = listening();
        boolean[] active = {false};
        KeySurfaceKt.pairKeys(test.canvas, () -> active[0], (id, gen, focused, send) -> send.invoke(""));
        test.scene.getNewKeys$main().add(2);
        test.arrives(null);
        test.expect();
        check(test.scene.getNewKeys$main().equals(List.of(2, 3)), "a covered page took " + test.scene.getNewKeys$main());
        // A dialog can open between the update and the focus.
        active[0] = true;
        test.canvas.postsForTest = new ArrayList<>();
        test.canvas.onSceneUpdated();
        check(test.scene.getNewKeys$main().equals(List.of(3)), "the page took " + test.scene.getNewKeys$main());
        active[0] = false;
        test.canvas.postsForTest.forEach(Runnable::run);
        test.expect();
    }

    private static void aGameKeepsItsTouches() {
        var test = new KeySurfaceTest();
        test.canvas.setPassThroughUnclaimedTouches(true);
        var touch = MotionEvent.obtain(1L, 1L, MotionEvent.ACTION_DOWN, 50, 50, 0);
        check(!test.canvas.onTouchEvent(touch), "the page took the touch of a game");
        touch.recycle();
        test.press(KEYCODE_A, 0, 0);
        test.expect("2 a|KeyA|false|false");
    }

    /** The drawn buttons of a page, before its canvas and its box. */
    private static void drawnButtonsAreStops() {
        var test = new KeySurfaceTest();
        test.button(4, 0);
        test.button(5, FLAG_DISABLED);
        test.update(4, 5, 2, 3);
        var stops = test.stops();
        var ids = stops.stream().map(View::getTag).toList();
        check(ids.equals(List.of(4, 2, 3)), "stops " + ids);
        check(stops.get(0).requestFocus(View.FOCUS_FORWARD, null), "the button takes no focus");
        for (int key : new int[]{KEYCODE_ENTER, KEYCODE_SPACE}) {
            check(test.press(key, 0, 0) && test.press(key, 1, 0) && test.pressed.isEmpty(), "a press before the release");
            check(test.canvas.dispatchKeyEvent(new KeyEvent(ACTION_UP, key)), "the release went on");
            check(test.pressed.equals(List.of(4)), "pressed " + test.pressed);
            test.pressed.clear();
        }
        test.press(KEYCODE_ENTER, 0, 0);
        check(stops.get(2).requestFocus(View.FOCUS_FORWARD, null), "the box takes no focus");
        test.canvas.dispatchKeyEvent(new KeyEvent(ACTION_UP, KEYCODE_ENTER));
        check(test.pressed.isEmpty(), "the button of an earlier focus was pressed");
        test.press(KEYCODE_A, 0, 0);
        test.expect("3 a|KeyA|false|false");
    }

    /** A button of 60 by 20 dp at 0, 80, turned by a quarter around its center, in pixels. */
    private static void aStopTurnsWithItsButton() {
        var test = new KeySurfaceTest();
        test.button(4, 0).setWidth(60);
        var turn = java.nio.ByteBuffer.allocate(64).order(java.nio.ByteOrder.LITTLE_ENDIAN);
        turn.putInt(0x45585446).put((byte) 3).putInt(0).putInt(1).putInt(4);
        turn.putFloat(0).putFloat(0).putFloat(0).putFloat(0).putFloat(0).putFloat(90).flip();
        test.scene.getTransforms$main().applyTail(turn, test.scene);
        test.update(4, 3);
        var stop = test.stops().get(0);
        var box = List.of(stop.getLeft(), stop.getTop(), stop.getLeft() + stop.getWidth(), stop.getTop() + stop.getHeight());
        var turned = List.of(40, 120, 80, 240);
        for (int i = 0; i < 4; i++) check(Math.abs(box.get(i) - turned.get(i)) <= 1, "the turned stop is at " + box);
    }

    /** The keyboard's focus stays with an element that a wheel scrolled away. */
    private static void anElementOutOfSightIsPressed() {
        var test = new KeySurfaceTest();
        var button = test.button(4, 0);
        test.update(4, 3);
        check(test.stops().get(0).requestFocus(View.FOCUS_FORWARD, null), "the button takes no focus");
        button.setY(500);
        test.update(4, 3);
        test.press(KEYCODE_ENTER, 0, 0);
        test.canvas.dispatchKeyEvent(new KeyEvent(ACTION_UP, KEYCODE_ENTER));
        check(test.pressed.equals(List.of(4)), "pressed " + test.pressed);
    }

    /** A slider at 20 dp and a button at 100 dp, over a box that takes keys. */
    private static void onlyAFocusedSliderMoves() {
        var test = new KeySurfaceTest();
        var slider = test.button(6, 0);
        slider.setKind(KIND_RANGE);
        slider.setY(20);
        test.button(5, 0);
        SliderKt.readSlider(test.scene, slider, ByteBuffer.allocate(17).putFloat(5).putFloat(0).putFloat(10).putFloat(1).put((byte) 0).flip());
        test.update(6, 3, 5);
        var stops = test.stops();
        List<Runnable> ways = List.of(
                () -> check(stops.get(2).requestFocus(View.FOCUS_FORWARD, null), "the button takes no focus"),
                () -> {
                    for (int action : new int[]{MotionEvent.ACTION_DOWN, MotionEvent.ACTION_UP}) {
                        var touch = MotionEvent.obtain(1L, 1L, action, 50, 110, 0);
                        test.canvas.dispatchTouchEvent(touch);
                        touch.recycle();
                    }
                },
                () -> {
                    KeySurfaceKt.commandKeys(test.canvas, 3, false);
                    KeySurfaceKt.commandKeys(test.canvas, 0, true);
                },
                () -> {
                    test.canvas.setFocusedForTest(false);
                    test.canvas.setFocusedForTest(true);
                });
        for (var leave : ways) {
            check(stops.get(0).requestFocus(View.FOCUS_FORWARD, null), "the slider takes no focus");
            check(test.press(KEYCODE_DPAD_UP, 0, 0) && test.heard.size() == 2, "the slider heard " + test.heard);
            test.heard.clear();
            leave.run();
            check(!test.press(KEYCODE_DPAD_UP, 0, 0), "an arrow key moved a slider without the focus");
            test.expect();
        }
    }

    private static void spacePressesNoLink() {
        var test = new KeySurfaceTest();
        test.button(4, 0).setRole(ROLE_LINK);
        test.update(4);
        check(test.stops().get(0).requestFocus(View.FOCUS_FORWARD, null), "the link takes no focus");
        for (int key : new int[]{KEYCODE_SPACE, KEYCODE_ENTER}) {
            boolean enter = key == KEYCODE_ENTER;
            check(test.press(key, 0, 0) == enter, "key " + key);
            test.canvas.dispatchKeyEvent(new KeyEvent(ACTION_UP, key));
            check(test.pressed.equals(enter ? List.of(4) : List.of()), "key " + key + " pressed " + test.pressed);
        }
    }

    private static void mouseSourceWithoutMouseTool() {
        var event = MotionEvent.obtain(1L, 1L, MotionEvent.ACTION_DOWN, 50, 50, 0);
        event.setSource(android.view.InputDevice.SOURCE_MOUSE);
        check(EventFactsKt.pressFacts(event, 0) == 0, "a mouse press was reported as touch");
    }

    static void run() {
        mouseSourceWithoutMouseTool();
        drawnButtonsAreStops();
        aStopTurnsWithItsButton();
        anElementOutOfSightIsPressed();
        onlyAFocusedSliderMoves();
        spacePressesNoLink();
        hardwareKeys();
        softwareKeys();
        focusAndBlur();
        eachMoveIsOneBlurAndOneFocus();
        autofocusGivesANewElementTheKeysOnce();
        autofocusWaitsForNoCoveredSurface();
        aRefusedFocusEndsTheOldOne();
        aGameKeepsItsTouches();
        System.out.println("KeySurfaceTest passed");
    }
}

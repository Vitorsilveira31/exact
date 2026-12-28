package exact.android;

import static android.view.MotionEvent.*;

/** When the canvas ends the press under a swipe. The recognizer's answers are scripted. */
final class KneePressTest {
    private static final int BEGAN = 1, CHANGED = 2, ENDED = 3, WAITS = 8;
    private static final String KNEE = "swipe(both, knee=40, cancel-press=knee)";

    /** Presses the button inside a swipe, moves by each `{dx, dy, answer}`, lifts, and counts the presses. */
    private static void check(String why, int presses, String spec, int[]... moves) {
        int[] answers = new int[moves.length];
        for (int i = 0; i < moves.length; i++) answers[i] = moves[i][2];
        var touch = begin(spec, answers);
        touch.expect(looksPressed(touch), why + ": no pressed look");
        for (int i = 0; i < moves.length; i++) {
            boolean lifts = i == moves.length - 1;
            touch.sendAt(lifts ? ACTION_UP : ACTION_MOVE, 7, 80 + moves[i][0], 300 + moves[i][1], -1, 0, 0, 0);
            boolean waits = (moves[i][2] & WAITS) != 0;
            if (!lifts) touch.expect(looksPressed(touch) == waits, why + ": the pressed look after move " + i);
        }
        touch.expect(touch.presses.size() == presses, why + ": " + touch.presses.size() + " presses");
        // The next contact starts afresh.
        touch.presses.clear();
        Native.steps.clear();
        touch.owner(ACTION_DOWN, 300);
        touch.owner(ACTION_UP, 300);
        touch.expect(touch.presses.size() == 1, why + ": lost the next tap");
    }

    static void run() {
        check("short of the knee", 1, KNEE,
                new int[]{20, 0, BEGAN | WAITS}, new int[]{50, 0, CHANGED | WAITS}, new int[]{50, 0, ENDED | WAITS});
        check("past the knee and back", 0, KNEE,
                new int[]{20, 0, BEGAN | WAITS}, new int[]{70, 0, CHANGED},
                new int[]{30, 0, CHANGED}, new int[]{30, 0, ENDED});
        check("past the knee with the release", 0, KNEE,
                new int[]{20, 0, BEGAN | WAITS}, new int[]{70, 0, ENDED});
        // Such as a swipe that waits for a long press.
        check("away and back without a swipe", 0, KNEE, new int[]{100, 0, 0}, new int[]{0, 0, 0});
        check("off the button", 0, KNEE,
                new int[]{20, 0, BEGAN | WAITS}, new int[]{20, 500, ENDED | WAITS});
        check("a swipe without the option", 0, "swipe(both, knee=40)",
                new int[]{20, 0, BEGAN}, new int[]{20, 0, ENDED});

        for (boolean animates : new boolean[]{true, false}) for (int shift : new int[]{0, 60}) {
            narrowButton(animates, shift);
        }

        secondFinger("short of the knee", BEGAN | WAITS, 0);
        // The recognizer counts each new finger as a new press.
        secondFinger("past the knee", CHANGED, CHANGED | WAITS);
    }

    /** The card carries a button of 36 by 45. The canvas can also move under the finger, as with a keyboard. */
    private static void narrowButton(boolean animates, int shift) {
        String why = "a narrow button, animations " + animates + ", canvas moved by " + shift;
        var touch = begin("swipe(both, knee=64, cancel-press=knee)", BEGAN | WAITS, ENDED | WAITS);
        touch.list.setX(62);
        touch.list.setWidth(36);
        android.animation.ValueAnimator.enabled = animates;
        Native.style = new double[]{45, 0, 1, 0, 1, Double.NaN, 0, 0, 1};
        Native.landsOnLift = true;
        try {
            for (int action : new int[]{ACTION_MOVE, ACTION_UP}) {
                var event = android.view.MotionEvent.obtain(1L, touch.time += 20, action, 125, 300, 0);
                event.setPointerIdForTest(7);
                event.setLocation(125 - shift, 300);
                touch.canvas.onTouchEvent(event);
                event.recycle();
            }
            touch.expect((Native.style[0] == 0) != animates, why + ": the card after the lift");
            touch.expect(touch.presses.size() == 1, why + ": " + touch.presses.size() + " presses");
        } finally {
            android.animation.ValueAnimator.enabled = true;
            Native.style = null;
            Native.landsOnLift = false;
            Native.steps.clear();
        }
    }

    /** A second finger comes and goes during the drag. The first then moves back and lifts. */
    private static void secondFinger(String why, int before, int after) {
        var touch = begin(KNEE, before, 0, 0, after, ENDED | WAITS);
        touch.sendAt(ACTION_MOVE, 7, 100, 300, -1, 0, 0, 0);
        touch.sendAt(ACTION_POINTER_DOWN | (1 << 8), 7, 100, 300, 9, 200, 300, 0);
        touch.sendAt(ACTION_POINTER_UP | (1 << 8), 7, 100, 300, 9, 200, 300, 0);
        touch.sendAt(ACTION_MOVE, 7, 90, 300, -1, 0, 0, 0);
        touch.sendAt(ACTION_UP, 7, 90, 300, -1, 0, 0, 0);
        touch.expect(touch.presses.isEmpty(), "a second finger " + why + " ends the press");
        Native.steps.clear();
    }

    /** Presses the button inside a swipe, whose recognizer gives these answers to the next samples. */
    private static CanvasHandoffTest begin(String spec, int... answers) {
        var touch = new CanvasHandoffTest(false);
        touch.scene.getNodes().get(1).setGestureSpec(spec);
        touch.registerSheet(true);
        Native.steps.clear();
        Native.steps.add(0);
        for (int answer : answers) Native.steps.add(answer);
        touch.sendAt(ACTION_DOWN, 7, 80, 300, -1, 0, 0, 0);
        return touch;
    }

    /** Whether the button shows the wave of a press. */
    private static boolean looksPressed(CanvasHandoffTest touch) {
        try {
            var ripple = ExactCanvasView.class.getDeclaredField("ripple");
            ripple.setAccessible(true);
            return ((PressRipple) ripple.get(touch.canvas)).getTargetId() != 0;
        } catch (ReflectiveOperationException e) {
            throw new AssertionError(e);
        }
    }
}

package android.animation;

/** Runs only when a test calls it. */
public final class ValueAnimator extends Animator {
    public interface AnimatorUpdateListener { void onAnimationUpdate(ValueAnimator animation); }

    public static boolean enabled = true;
    public static ValueAnimator started;
    private final int end;
    private int value;
    private AnimatorUpdateListener update;

    private ValueAnimator(int start, int end) {
        value = start;
        this.end = end;
    }

    public static boolean areAnimatorsEnabled() { return enabled; }
    public static ValueAnimator ofInt(int... values) { return new ValueAnimator(values[0], values[1]); }
    public ValueAnimator setDuration(long milliseconds) { return this; }
    public void setInterpolator(TimeInterpolator interpolator) {}
    public void addUpdateListener(AnimatorUpdateListener value) { update = value; }
    public Object getAnimatedValue() { return value; }
    public void start() { started = this; }

    // The platform runs an animation that has ended once more.
    @Override
    public void end() { finishForTest(); }

    public void finishForTest() {
        value = end;
        update.onAnimationUpdate(this);
        listener.onAnimationEnd(this);
    }
}

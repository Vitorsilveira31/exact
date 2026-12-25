package android.animation;

public abstract class Animator {
    public interface AnimatorListener {
        void onAnimationStart(Animator animation);
        void onAnimationEnd(Animator animation);
        void onAnimationCancel(Animator animation);
        void onAnimationRepeat(Animator animation);
    }

    protected AnimatorListener listener;

    public void addListener(AnimatorListener value) { listener = value; }
    public void end() {}
    public void cancel() { listener.onAnimationEnd(this); }
}

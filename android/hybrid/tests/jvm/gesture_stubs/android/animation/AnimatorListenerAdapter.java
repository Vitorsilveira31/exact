package android.animation;

public abstract class AnimatorListenerAdapter implements Animator.AnimatorListener {
    public void onAnimationStart(Animator animation) {}
    public void onAnimationEnd(Animator animation) {}
    public void onAnimationCancel(Animator animation) {}
    public void onAnimationRepeat(Animator animation) {}
}

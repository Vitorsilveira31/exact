package android.view;

/**
 * Installing the decor reads the theme's contrast setting, as Android's window does. From Android 15,
 * a light theme also forces dark navigation buttons until the app gives the bar a colour.
 */
public final class Window {
    private final View decor;
    private boolean installed;
    private boolean contrast;
    public boolean forcesDarkButtonsForTest = android.os.Build.VERSION.SDK_INT >= 35;

    public Window(View decor) { this.decor = decor; }

    public View peekDecorView() { return installed ? decor : null; }

    public View getDecorView() {
        if (!installed) contrast = true;
        installed = true;
        return decor;
    }

    public void setNavigationBarContrastEnforced(boolean enforced) { contrast = enforced; }
    public boolean isNavigationBarContrastEnforced() { return contrast; }
    public void setDecorFitsSystemWindows(boolean fits) {}
    public void setStatusBarColor(int color) {}
    public android.graphics.drawable.Drawable backgroundForTest;
    public float elevationForTest = 24f;
    public void setElevation(float elevation) { elevationForTest = elevation; }
    public int writesForTest;
    private WindowManager.LayoutParams attributes = new WindowManager.LayoutParams();
    public void setBackgroundDrawable(android.graphics.drawable.Drawable drawable) { backgroundForTest = drawable; }
    public void setDimAmount(float amount) { writesForTest++; attributes.dimAmount = amount; }
    public WindowManager.LayoutParams getAttributes() { return attributes; }
    public void setAttributes(WindowManager.LayoutParams next) { writesForTest++; attributes = next; }
    public android.content.Context getContext() { return decor.getContext(); }
    public void setNavigationBarColor(int color) { forcesDarkButtonsForTest = false; }
}

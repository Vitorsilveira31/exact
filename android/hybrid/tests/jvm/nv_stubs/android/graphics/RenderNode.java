package android.graphics;

/** Keeps the canvas that records its content, and how it is shown. */
public final class RenderNode {
    public final RecordingCanvas recorded = new RecordingCanvas();
    public final String label;
    public float x, y, scaleX = 1, scaleY = 1, rotation, alpha = 1;
    public int top, bottom;
    private int width;

    public RenderNode(String label) { this.label = label; }
    public boolean setPosition(int left, int top, int right, int bottom) {
        width = right - left;
        this.top = top;
        this.bottom = bottom;
        return true;
    }
    public int getWidth() { return width; }
    public int getHeight() { return bottom - top; }
    public boolean setClipToBounds(boolean clip) { return true; }
    public float pivotX, pivotY;
    public float getPivotX() { return pivotX; }
    public float getPivotY() { return pivotY; }
    public boolean setPivotX(float value) { pivotX = value; return true; }
    public boolean setPivotY(float value) { pivotY = value; return true; }
    public boolean setTranslationX(float value) { x = value; return true; }
    public boolean setTranslationY(float value) { y = value; return true; }
    public boolean setScaleX(float value) { scaleX = value; return true; }
    public boolean setScaleY(float value) { scaleY = value; return true; }
    public boolean setRotationZ(float value) { rotation = value; return true; }
    public boolean setAlpha(float value) { alpha = value; return true; }
    public RecordingCanvas beginRecording() {
        recorded.ops.clear();
        recorded.drawn.clear();
        return recorded;
    }
    public RecordingCanvas beginRecording(int width, int height) { return beginRecording(); }
    public boolean hasDisplayList() { return true; }
    public void discardDisplayList() {}
    public void endRecording() {}
}

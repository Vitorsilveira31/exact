package android.media;

public final class MediaTimestamp {
    private final float rate;
    MediaTimestamp(float rate) { this.rate = rate; }
    public float getMediaClockRate() { return rate; }
}

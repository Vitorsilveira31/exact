package android.graphics;

import java.io.IOException;
import java.io.OutputStream;
import java.nio.Buffer;
import java.nio.ByteBuffer;

public class Bitmap {
    public enum Config {
        ARGB_8888
    }

    public enum CompressFormat {
        PNG
    }

    private final int width;
    private final int height;
    final int[] pixels;

    private Bitmap(int width, int height) {
        this.width = width;
        this.height = height;
        this.pixels = new int[width * height];
    }

    public static Bitmap createBitmap(int width, int height, Config config) {
        return new Bitmap(width, height);
    }

    /** Each pixel blends the four around its centre, so half the size averages all of them. */
    public static Bitmap createScaledBitmap(Bitmap from, int width, int height, boolean filter) {
        if (width <= 0 || height <= 0) throw new IllegalArgumentException("width and height must be > 0");
        if (from.width == width && from.height == height) return from;
        var to = new Bitmap(width, height);
        for (int i = 0; i < to.pixels.length; i++) {
            float x = Math.max(0, (i % width + 0.5f) * from.width / width - 0.5f);
            float y = Math.max(0, (i / width + 0.5f) * from.height / height - 0.5f);
            for (int shift = 0; shift < 32; shift += 8) {
                float sum = 0;
                for (int corner = 0; corner < 4; corner++) {
                    int column = (int) x + corner % 2;
                    int row = (int) y + corner / 2;
                    float weight = (1 - Math.abs(x - column)) * (1 - Math.abs(y - row));
                    int pixel = from.getPixel(Math.min(column, from.width - 1), Math.min(row, from.height - 1));
                    sum += weight * (pixel >>> shift & 255);
                }
                to.pixels[i] |= Math.round(sum) << shift;
            }
        }
        return to;
    }

    public Bitmap copy(Config config, boolean mutable) {
        var to = new Bitmap(width, height);
        to.copyPixelsFromBuffer(ByteBuffer.wrap(bytes()));
        return to;
    }

    public void copyPixelsToBuffer(Buffer to) {
        ((ByteBuffer) to).put(bytes());
    }

    public void copyPixelsFromBuffer(Buffer from) {
        ((ByteBuffer) from).asIntBuffer().get(pixels);
    }

    private byte[] bytes() {
        var bytes = ByteBuffer.allocate(getAllocationByteCount());
        bytes.asIntBuffer().put(pixels);
        return bytes.array();
    }

    /** The width, the height and the pixels stand in for a PNG file. */
    public boolean compress(CompressFormat format, int quality, OutputStream to) {
        try {
            to.write(ByteBuffer.allocate(8).putInt(width).putInt(height).array());
            to.write(bytes());
            return true;
        } catch (IOException e) {
            return false;
        }
    }

    public void recycle() {}

    public void prepareToDraw() {}

    public int getAllocationByteCount() {
        return pixels.length * Integer.BYTES;
    }

    public int getWidth() {
        return width;
    }

    public int getHeight() {
        return height;
    }

    public int getPixel(int x, int y) {
        return pixels[y * width + x];
    }

    public void setPixel(int x, int y, int color) {
        pixels[y * width + x] = color;
    }
}

package android.graphics;

import android.content.res.AssetManager;
import android.util.Size;
import java.io.ByteArrayInputStream;
import java.io.File;
import java.io.IOException;
import java.nio.ByteBuffer;
import javax.imageio.ImageIO;

// Keep the source dimensions separate from the requested thumbnail. As on Android, a smaller
// size leaves out rows and columns of a PNG. Two file names stand for errors of the platform.
public class ImageDecoder {
    public record Source(File file, byte[] bytes) {}
    public record ImageInfo(Size getSize, String getMimeType) {}
    private int width, height;

    public void setAllocator(int allocator) {}
    public void setMemorySizePolicy(int policy) {}
    public void setTargetSize(int width, int height) {
        this.width = width;
        this.height = height;
    }
    public void setTargetSampleSize(int sample) {
        setTargetSize(Math.max(1, width / sample), Math.max(1, height / sample));
    }
    public interface OnHeaderDecodedListener {
        void onHeaderDecoded(ImageDecoder decoder, ImageInfo info, Source source);
    }

    public static Source createSource(AssetManager assets, String path) {
        return new Source(new File(assets.root(), path), null);
    }

    public static Source createSource(ByteBuffer buffer) {
        byte[] bytes = new byte[buffer.remaining()];
        buffer.get(bytes);
        return new Source(null, bytes);
    }

    public static Bitmap decodeBitmap(Source source, OnHeaderDecodedListener listener) throws IOException {
        String name = source.file() == null ? "" : source.file().getName();
        if (name.equals("too-large.png")) throw new OutOfMemoryError();
        if (name.equals("missing-method.png")) throw new NoSuchMethodError();
        Object input = source.file() != null ? source.file() : new ByteArrayInputStream(source.bytes());
        try (var stream = ImageIO.createImageInputStream(input)) {
            var readers = ImageIO.getImageReaders(stream);
            if (!readers.hasNext()) throw new IOException("invalid image");
            var reader = readers.next();
            try {
                reader.setInput(stream);
                var decoder = new ImageDecoder();
                var size = new Size(reader.getWidth(0), reader.getHeight(0));
                decoder.setTargetSize(size.getWidth(), size.getHeight());
                String mime = reader.getOriginatingProvider().getMIMETypes()[0];
                listener.onHeaderDecoded(decoder, new ImageInfo(size, mime), source);
                var bitmap = Bitmap.createBitmap(decoder.width, decoder.height, Bitmap.Config.ARGB_8888);
                var picture = reader.read(0);
                for (int y = 0; y < decoder.height; y++) {
                    int row = (2 * y + 1) * size.getHeight() / (2 * decoder.height);
                    for (int x = 0; x < decoder.width; x++) {
                        int column = (2 * x + 1) * size.getWidth() / (2 * decoder.width);
                        bitmap.setPixel(x, y, picture.getRGB(column, row));
                    }
                }
                return bitmap;
            } finally {
                reader.dispose();
            }
        }
    }
}

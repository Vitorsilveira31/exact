package dev.exact.c23;

import android.graphics.Bitmap;
import android.graphics.ImageFormat;
import android.hardware.camera2.CameraCaptureSession;
import android.hardware.camera2.CameraCharacteristics;
import android.hardware.camera2.CameraDevice;
import android.hardware.camera2.CameraManager;
import android.media.Image;
import android.media.ImageReader;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.Looper;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.widget.FrameLayout;
import com.google.zxing.BarcodeFormat;
import com.google.zxing.BinaryBitmap;
import com.google.zxing.DecodeHintType;
import com.google.zxing.MultiFormatReader;
import com.google.zxing.PlanarYUVLuminanceSource;
import com.google.zxing.ReaderException;
import com.google.zxing.common.HybridBinarizer;
import com.google.zxing.qrcode.QRCodeWriter;
import java.util.Arrays;
import java.util.Collections;

final class Barcodes implements Stock.Codes {
    @Override public Bitmap label(String text) {
        int side = 384;
        com.google.zxing.common.BitMatrix bits;
        try {
            bits = new QRCodeWriter().encode(text, BarcodeFormat.QR_CODE, side, side);
        } catch (com.google.zxing.WriterException e) {
            return null;
        }
        int[] pixels = new int[side * side];
        for (int i = 0; i < pixels.length; i++)
            pixels[i] = bits.get(i % side, i / side) ? 0xff000000 : 0xffffffff;
        return Bitmap.createBitmap(pixels, side, side, Bitmap.Config.ARGB_8888);
    }

    @Override public String decode(byte[] y, int w, int h) {
        var plane = new PlanarYUVLuminanceSource(y, w, h, 0, 0, w, h, false);
        var bitmap = new BinaryBitmap(new HybridBinarizer(plane));
        for (var hint : new DecodeHintType[]{DecodeHintType.TRY_HARDER, DecodeHintType.PURE_BARCODE}) {
            try {
                return new MultiFormatReader().decode(bitmap, Collections.singletonMap(hint, true)).getText();
            } catch (ReaderException ignored) {}
        }
        return null;
    }

    @Override public Runnable start(FrameLayout frame, Stock.Result result) {
        SurfaceView view = new SurfaceView(frame.getContext());
        view.getHolder().setFixedSize(640, 480);
        Preview preview = new Preview(view, result);
        view.getHolder().addCallback(preview);
        frame.addView(view, -1, -1);
        return () -> {
            view.getHolder().removeCallback(preview);
            preview.close();
            frame.removeView(view);
        };
    }

    // The UI thread owns the camera session. Only the decoder worker reads
    // the image planes, and its results expire with the corresponding surface.
    private final class Preview implements SurfaceHolder.Callback {
        final Handler main = new Handler(Looper.getMainLooper());
        final CameraManager manager;
        final Stock.Result result;
        Capture current;

        Preview(SurfaceView view, Stock.Result result) {
            manager = view.getContext().getSystemService(CameraManager.class);
            this.result = result;
        }

        @Override public void surfaceCreated(SurfaceHolder holder) {
            try {
                for (String id : manager.getCameraIdList()) {
                    Integer side = manager.getCameraCharacteristics(id).get(CameraCharacteristics.LENS_FACING);
                    if (side == null || side != CameraCharacteristics.LENS_FACING_BACK) continue;
                    current = new Capture(holder.getSurface());
                    manager.openCamera(id, current, main);
                    return;
                }
                result.report(Stock.UNAVAILABLE, "No camera");
            } catch (Exception error) {
                close();
                result.report(Stock.UNAVAILABLE, "Camera unavailable");
            }
        }

        @Override public void surfaceChanged(SurfaceHolder holder, int format, int w, int h) {}
        @Override public void surfaceDestroyed(SurfaceHolder holder) { close(); }

        void close() {
            Capture old = current;
            current = null;
            if (old == null) return;
            if (old.device != null) old.device.close();
            old.reader.setOnImageAvailableListener(null, null);
            old.frames.post(() -> {
                old.reader.close();
                old.worker.quitSafely();
            });
        }

        private final class Capture extends CameraDevice.StateCallback {
            final Surface preview;
            final ImageReader reader = ImageReader.newInstance(640, 480, ImageFormat.YUV_420_888, 2);
            final HandlerThread worker = new HandlerThread("Stocktake QR");
            final Handler frames;
            CameraDevice device;
            boolean scanned;

            Capture(Surface preview) {
                this.preview = preview;
                worker.start();
                frames = new Handler(worker.getLooper());
            }

            @Override public void onOpened(CameraDevice camera) {
                if (current != this) {
                    camera.close();
                    return;
                }
                device = camera;
                reader.setOnImageAvailableListener(this::inspect, frames);
                try {
                    var request = device.createCaptureRequest(CameraDevice.TEMPLATE_PREVIEW);
                    request.addTarget(preview);
                    request.addTarget(reader.getSurface());
                    device.createCaptureSession(Arrays.asList(preview, reader.getSurface()),
                            new CameraCaptureSession.StateCallback() {
                                @Override public void onConfigured(CameraCaptureSession session) {
                                    if (current != Capture.this) {
                                        session.close();
                                        return;
                                    }
                                    try {
                                        session.setRepeatingRequest(request.build(), null, main);
                                    } catch (Exception e) { fail(); }
                                }
                                @Override public void onConfigureFailed(CameraCaptureSession session) { fail(); }
                            }, main);
                } catch (Exception e) { fail(); }
            }

            private void inspect(ImageReader source) {
                try (Image image = source.acquireLatestImage()) {
                    if (scanned || image == null) return;
                    int width = image.getWidth(), height = image.getHeight();
                    byte[] pixels = new byte[width * height];
                    var plane = image.getPlanes()[0];
                    var bytes = plane.getBuffer();
                    for (int row = 0; row < height; row++) {
                        bytes.position(row * plane.getRowStride());
                        bytes.get(pixels, row * width, width);
                    }
                    String code = decode(pixels, width, height);
                    if (code != null) {
                        scanned = true;
                        main.post(() -> {
                            if (current == this) result.report(Stock.SCANNED, code);
                        });
                    }
                } catch (RuntimeException e) { main.post(this::fail); }
            }

            private void fail() {
                if (current != this) return;
                close();
                result.report(Stock.UNAVAILABLE, "Camera unavailable");
            }

            @Override public void onDisconnected(CameraDevice device) {
                device.close();
                fail();
            }
            @Override public void onError(CameraDevice device, int error) { onDisconnected(device); }
        }
    }
}

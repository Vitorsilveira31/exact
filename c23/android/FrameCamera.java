package dev.exact.c23;

import android.graphics.Bitmap;
import android.graphics.Matrix;
import android.graphics.Rect;
import android.graphics.SurfaceTexture;
import android.hardware.camera2.CameraCaptureSession;
import android.hardware.camera2.CameraCharacteristics;
import android.hardware.camera2.CameraDevice;
import android.hardware.camera2.CameraManager;
import android.hardware.camera2.CaptureRequest;
import android.hardware.camera2.params.MeteringRectangle;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.Looper;
import android.util.Size;
import android.view.Surface;
import android.view.TextureView;
import java.util.Collections;
import java.util.function.Consumer;
import static android.hardware.camera2.CameraCharacteristics.*;

final class FrameCamera implements Frame.Camera, TextureView.SurfaceTextureListener {
    private final TextureView preview;
    private final Handler main = new Handler(Looper.getMainLooper());
    private final CameraManager manager;
    private final HandlerThread thread = new HandlerThread("Frame.camera");
    private final Handler worker;
    private CameraDevice camera;
    private CameraCaptureSession session;
    private Surface surface;
    private CameraCharacteristics lens;
    private Size size;
    private int angle;
    private boolean active = true, opening, configured, ready;
    private Consumer<Boolean> notify;
    private final Runnable timeout = () -> result(false);

    FrameCamera(TextureView preview) {
        this.preview = preview;
        manager = preview.getContext().getSystemService(CameraManager.class);
        thread.start();
        worker = new Handler(thread.getLooper());
    }

    @Override public void start(Consumer<Boolean> notify) {
        this.notify = notify;
        main.postDelayed(timeout, 10000);
        preview.setSurfaceTextureListener(this);
        if (preview.isAvailable()) onSurfaceTextureAvailable(preview.getSurfaceTexture(),
                preview.getWidth(), preview.getHeight());
    }

    private void result(boolean ok) {
        main.removeCallbacks(timeout);
        if (notify != null) notify.accept(ok);
    }

    private interface CameraWork { void run() throws Exception; }
    private void attempt(CameraWork work) {
        if (!active) return;
        try { work.run(); }
        catch (Exception e) { main.post(timeout); }
    }

    @Override public void onSurfaceTextureAvailable(SurfaceTexture texture, int width, int height) {
        worker.post(() -> attempt(() -> {
            for (String id : manager.getCameraIdList()) {
                CameraCharacteristics info = manager.getCameraCharacteristics(id);
                Integer facing = info.get(LENS_FACING);
                if (facing == null || facing != LENS_FACING_BACK) continue;
                lens = info;
                Integer rotation = lens.get(SENSOR_ORIENTATION);
                angle = rotation == null ? 0 : rotation;
                Size[] choices = lens.get(SCALER_STREAM_CONFIGURATION_MAP).getOutputSizes(SurfaceTexture.class);
                Size smallest = null, best = null;
                for (Size option : choices) {
                    if (smallest == null || area(option) < area(smallest)) smallest = option;
                    if (option.getWidth() <= 1920 && option.getHeight() <= 1080
                            && (best == null || area(option) > area(best))) best = option;
                }
                size = best == null ? smallest : best;
                texture.setDefaultBufferSize(size.getWidth(), size.getHeight());
                surface = new Surface(texture);
                main.post(() -> {
                    if (notify != null) {
                        configured = true;
                        align();
                    }
                });
                manager.openCamera(id, devices, worker);
                opening = true;
                return;
            }
            main.post(timeout);
        }));
    }

    private static int area(Size s) { return s.getWidth() * s.getHeight(); }

    private final CameraDevice.StateCallback devices = new CameraDevice.StateCallback() {
        @Override public void onOpened(CameraDevice device) {
            if (!active) {
                device.close();
                return;
            }
            camera = device;
            attempt(() -> device.createCaptureSession(Collections.singletonList(surface), sessions, worker));
        }

        @Override public void onDisconnected(CameraDevice device) {
            device.close();
            main.post(timeout);
        }
        @Override public void onError(CameraDevice device, int error) { onDisconnected(device); }
        @Override public void onClosed(CameraDevice device) {
            opening = false;
            if (!active) thread.quitSafely();
        }
    };

    private final CameraCaptureSession.StateCallback sessions = new CameraCaptureSession.StateCallback() {
        @Override public void onConfigured(CameraCaptureSession capture) {
            if (!active) {
                capture.close();
                return;
            }
            session = capture;
            attempt(() -> {
                CaptureRequest.Builder request = camera.createCaptureRequest(CameraDevice.TEMPLATE_PREVIEW);
                request.addTarget(surface);
                capture.setRepeatingRequest(request.build(), null, worker);
                main.post(() -> ready = notify != null);
            });
        }
        @Override public void onConfigureFailed(CameraCaptureSession capture) { main.post(timeout); }
    };

    @Override public boolean onSurfaceTextureDestroyed(SurfaceTexture texture) {
        result(false);
        return true;
    }
    @Override public void onSurfaceTextureUpdated(SurfaceTexture texture) {
        if (ready) {
            ready = false;
            result(true);
        }
    }
    @Override public void onSurfaceTextureSizeChanged(SurfaceTexture texture, int w, int h) {
        if (configured) align();
    }

    private void align() {
        float w = preview.getWidth(), h = preview.getHeight();
        if (w == 0 || h == 0 || preview.getDisplay() == null) return;
        int rotation = preview.getDisplay().getRotation() * 90;
        int sw = angle % 180 == 0 ? size.getWidth() : size.getHeight();
        int sh = angle % 180 == 0 ? size.getHeight() : size.getWidth();
        float k = rotation % 180 == 0 ? Math.max(w / sw, h / sh) : Math.max(h / sw, w / sh);
        Matrix m = new Matrix();
        m.setScale(sw * k / w, sh * k / h, w / 2, h / 2);
        m.postRotate(-rotation, w / 2, h / 2);
        preview.setTransform(m);
    }

    @Override public void focus(float x, float y) {
        float[] point = {x, y};
        Matrix m = new Matrix();
        if (!preview.getTransform(new Matrix()).invert(m)) return;
        m.mapPoints(point);
        point[0] /= preview.getWidth();
        point[1] /= preview.getHeight();
        m.setRotate(-angle, .5f, .5f);
        m.mapPoints(point);
        worker.post(() -> attempt(() -> {
            Rect sensor = lens.get(SENSOR_INFO_ACTIVE_ARRAY_SIZE);
            Integer regions = lens.get(CONTROL_MAX_REGIONS_AF);
            int[] modes = lens.get(CONTROL_AF_AVAILABLE_MODES);
            if (sensor == null || regions == null || regions < 1 || modes == null || session == null) return;
            boolean auto = false;
            for (int mode : modes) if (mode == CaptureRequest.CONTROL_AF_MODE_AUTO) auto = true;
            if (!auto) return;
            float k = Math.min(sensor.width() / (float)size.getWidth(), sensor.height() / (float)size.getHeight());
            int cx = sensor.centerX() + (int)((point[0] - .5f) * size.getWidth() * k);
            int cy = sensor.centerY() + (int)((point[1] - .5f) * size.getHeight() * k);
            int r = Math.max(1, sensor.width() / 20);
            Rect area = new Rect(cx-r, cy-r, cx+r, cy+r);
            if (!area.intersect(sensor)) return;
            var request = camera.createCaptureRequest(CameraDevice.TEMPLATE_PREVIEW);
            request.addTarget(surface);
            request.set(CaptureRequest.CONTROL_AF_MODE, CaptureRequest.CONTROL_AF_MODE_AUTO);
            request.set(CaptureRequest.CONTROL_AF_REGIONS, new MeteringRectangle[]{new MeteringRectangle(area, 1000)});
            session.setRepeatingRequest(request.build(), null, worker);
            request.set(CaptureRequest.CONTROL_AF_TRIGGER, CaptureRequest.CONTROL_AF_TRIGGER_START);
            session.capture(request.build(), null, worker);
        }));
    }

    @Override public Bitmap frame() { return preview.getBitmap(); }

    @Override public void close() {
        notify = null;
        main.removeCallbacks(timeout);
        preview.setSurfaceTextureListener(null);
        worker.post(() -> {
            active = false;
            if (session != null) session.close();
            if (camera != null) camera.close();
            if (surface != null) surface.release();
            if (!opening) thread.quitSafely();
        });
    }
}

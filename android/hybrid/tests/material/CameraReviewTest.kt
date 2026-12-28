package exact.local.camera

import android.Manifest.permission.CAMERA
import android.app.Activity
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Matrix
import android.graphics.drawable.BitmapDrawable
import android.view.TextureView
import android.view.ViewGroup
import android.widget.ImageView
import exact.android.ExactModuleContext
import exact.android.ExactNativeEvents
import org.junit.Assert.assertEquals
import org.junit.Assert.assertSame
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode
import org.robolectric.annotation.Implementation
import org.robolectric.annotation.Implements
import org.robolectric.shadow.api.Shadow
import org.robolectric.shadows.ShadowTextureView

internal class Capture(preview: TextureView, front: Boolean) : Lens {
    override fun start(result: (Boolean) -> Unit) = result(true)
    override fun close(completion: () -> Unit) = completion()
}

@Implements(TextureView::class)
class CameraTexture : ShadowTextureView() {
    lateinit var frame: Bitmap
    @Implementation fun getBitmap() = frame
}

@RunWith(RobolectricTestRunner::class)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
@Config(sdk = [29, 36], manifest = Config.NONE, qualifiers = "mdpi", shadows = [CameraTexture::class])
class CameraReviewTest {
    @Test fun reviewDrawsTheTextureWithTheShutterCropAfterResize() {
        val activity = Robolectric.buildActivity(Activity::class.java).setup().get()
        shadowOf(activity.application).grantPermissions(CAMERA)
        val module = exactModule(ExactModuleContext(activity))
        val events = ExactNativeEvents({ _, _ -> }, { _, _, _ -> })
        val finder = module.views.getValue("camera-preview").create(module, emptyMap(), events)
        val view = finder.view as ViewGroup
        val preview = view.getChildAt(0) as TextureView
        val photo = view.getChildAt(1) as ImageView
        val pixels = Bitmap.createBitmap(80, 80, Bitmap.Config.ARGB_8888)
        val bands = intArrayOf(Color.BLACK, Color.RED, Color.GREEN, Color.BLUE, Color.BLACK)
        for (y in 0 until 80) for (x in 0 until 80) pixels.setPixel(x, y, bands[y / 16])
        Shadow.extract<CameraTexture>(preview).frame = pixels
        view.onVisibilityAggregated(true)
        preview.setTransform(Matrix().apply {
            setScale(1f, 2f, 40f, 40f)
            postRotate(-90f, 40f, 40f)
        })
        photo.layout(0, 0, 80, 80)
        finder.command("shutter", emptyMap())
        preview.setTransform(null)
        photo.layout(0, 0, 40, 80)
        val result = Bitmap.createBitmap(40, 80, Bitmap.Config.ARGB_8888)
        photo.draw(Canvas(result))
        val held = (photo.drawable as BitmapDrawable).bitmap
        finder.destroy()

        // The middle 40 columns of the rotated crop show 4 red, 32 green and 4 blue.
        assertEquals(Color.RED, result.getPixel(1, 40))
        assertEquals(Color.GREEN, result.getPixel(8, 40))
        assertEquals(Color.BLUE, result.getPixel(38, 40))
        assertSame(pixels, held)
    }
}

@file:Suppress("UNUSED_PARAMETER")

package exact.android

import android.graphics.Canvas
import android.view.TextureView
import android.view.View

/** No file of a video holds its own mask. */
internal const val VIDEO_ALPHA = false

internal fun stackedVideoHolder(video: TextureView, page: View): View = video

internal fun Canvas.drawStackedVideo(video: TextureView, rows: Float, w: Float, h: Float, fitX: Float, fitY: Float) {}

package android.app

import android.graphics.Rect
import android.util.Rational

class PictureInPictureParams(val aspect: Rational?, val source: Rect?) {
    class Builder {
        private var aspect: Rational? = null
        private var source: Rect? = null
        fun setAspectRatio(value: Rational?) = apply { aspect = value }
        fun setSourceRectHint(value: Rect?) = apply { source = value }
        fun build() = PictureInPictureParams(aspect, source)
    }
}

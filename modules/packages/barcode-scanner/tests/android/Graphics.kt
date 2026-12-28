package android.graphics

import java.awt.geom.AffineTransform
import java.awt.geom.Point2D

class SurfaceTexture

class Matrix {
    private val whole = AffineTransform()

    private fun around(x: Float, y: Float, step: AffineTransform) = AffineTransform().apply {
        translate(x.toDouble(), y.toDouble())
        concatenate(step)
        translate(-x.toDouble(), -y.toDouble())
    }
    fun setScale(sx: Float, sy: Float, x: Float, y: Float) {
        whole.setTransform(around(x, y, AffineTransform.getScaleInstance(sx.toDouble(), sy.toDouble())))
    }
    fun postScale(sx: Float, sy: Float, x: Float, y: Float) =
        whole.preConcatenate(around(x, y, AffineTransform.getScaleInstance(sx.toDouble(), sy.toDouble())))
    fun postRotate(degrees: Float, x: Float, y: Float) =
        whole.preConcatenate(around(x, y, AffineTransform.getRotateInstance(Math.toRadians(degrees.toDouble()))))

    fun map(x: Int, y: Int) = Point2D.Double(x.toDouble(), y.toDouble()).let { whole.transform(it, it) }
        .let { Math.round(it.x) to Math.round(it.y) }
}

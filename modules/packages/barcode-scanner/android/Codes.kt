package exact.modules.exact_barcode_scanner

import com.google.zxing.BarcodeFormat
import com.google.zxing.BinaryBitmap
import com.google.zxing.Binarizer
import com.google.zxing.DecodeHintType
import com.google.zxing.LuminanceSource
import com.google.zxing.PlanarYUVLuminanceSource
import com.google.zxing.Reader
import com.google.zxing.Result
import com.google.zxing.ResultMetadataType
import com.google.zxing.ResultPoint
import com.google.zxing.aztec.AztecReader
import com.google.zxing.common.GlobalHistogramBinarizer
import com.google.zxing.common.HybridBinarizer
import com.google.zxing.common.PerspectiveTransform
import com.google.zxing.datamatrix.DataMatrixReader
import com.google.zxing.multi.qrcode.QRCodeMultiReader
import com.google.zxing.oned.CodaBarReader
import com.google.zxing.oned.Code128Reader
import com.google.zxing.oned.Code39Reader
import com.google.zxing.oned.Code93Reader
import com.google.zxing.oned.ITFReader
import com.google.zxing.oned.MultiFormatUPCEANReader
import com.google.zxing.pdf417.PDF417Reader
import com.google.zxing.qrcode.decoder.ErrorCorrectionLevel
import com.google.zxing.qrcode.decoder.Version
import kotlin.math.abs
import kotlin.math.max
import kotlin.math.min

/** A code in one picture, with its four corners in pixels, clockwise from the top left of the code when it is upright. */
internal class Sighting(val format: String, val value: String, val corners: List<ResultPoint>)

/** The brightness of a picture, row by row. */
internal class Luma(val width: Int, val height: Int, val bytes: ByteArray) {
    /** This picture after quarter turns clockwise. */
    fun turned(quarters: Int) = turned(width, height, width, quarters) { bytes[it] }

    fun half() = Luma(width / 2, height / 2, ByteArray((width / 2) * (height / 2))).also { small ->
        for (y in 0 until small.height) for (x in 0 until small.width) {
            val at = 2 * (y * width + x)
            val sum = (bytes[at].toInt() and 255) + (bytes[at + 1].toInt() and 255) +
                (bytes[at + width].toInt() and 255) + (bytes[at + width + 1].toInt() and 255)
            small.bytes[y * small.width + x] = (sum / 4).toByte()
        }
    }

    /** Paints over a code that was read, so that the next reading finds another one. */
    fun clear(corners: List<ResultPoint>) {
        val left = max(0, corners.minOf { it.x }.toInt())
        val right = min(width, corners.maxOf { it.x }.toInt() + 1)
        for (y in max(0, corners.minOf { it.y }.toInt())..min(height - 1, corners.maxOf { it.y }.toInt()))
            if (left < right) bytes.fill(-1, y * width + left, y * width + right)
    }

    companion object {
        /** Reads a picture with rows of [stride] bytes and turns it. */
        inline fun turned(width: Int, height: Int, stride: Int, quarters: Int, at: (Int) -> Byte): Luma {
            val end = (height - 1) * stride
            val (from, right, down) = when (quarters) {
                0 -> Triple(0, 1, stride)
                1 -> Triple(end, -stride, 1)
                2 -> Triple(end + width - 1, -1, -stride)
                else -> Triple(width - 1, stride, -1)
            }
            val upright = quarters % 2 == 0
            val picture = Luma(if (upright) width else height, if (upright) height else width, ByteArray(width * height))
            for (y in 0 until picture.height) for (x in 0 until picture.width)
                picture.bytes[y * picture.width + x] = at(from + x * right + y * down)
            return picture
        }
    }
}

/**
 * Reads the codes in the pictures of a camera. Each picture is read in one of four ways, in turn:
 * as it is, turned for linear codes that run downwards, at half its size for blurred or grainy
 * codes, and with one threshold for the whole picture for slanted ones.
 */
internal class CodeReader(val formats: Set<String>) {
    private var way = 0
    private val retail = RETAIL.filterKeys(formats::contains).values
    private val hints = mapOf(DecodeHintType.POSSIBLE_FORMATS to retail)
    private val readers = buildList<Reader> {
        if ("qr_code" in formats) add(QRCodeMultiReader())
        if ("data_matrix" in formats) add(DataMatrixReader())
        if ("aztec" in formats) add(AztecReader())
        if ("pdf417" in formats) add(PDF417Reader())
        if (retail.isNotEmpty()) add(MultiFormatUPCEANReader(hints))
        if ("code_39" in formats) add(Code39Reader())
        if ("code_93" in formats) add(Code93Reader())
        if ("code_128" in formats) add(Code128Reader())
        if ("itf" in formats) add(ITFReader())
        if ("codabar" in formats) add(CodaBarReader())
    }

    fun read(picture: Luma): List<Sighting> {
        val turn = way
        way = (way + 1) % 4
        return when (turn) {
            0 -> codes(picture, ::HybridBinarizer) { it }
            1 -> codes(picture.turned(1), ::HybridBinarizer) { ResultPoint(it.y, picture.height - it.x) }
            2 -> codes(picture.half(), ::HybridBinarizer) { ResultPoint(it.x * 2, it.y * 2) }
            else -> codes(picture, ::GlobalHistogramBinarizer) { it }
        }
    }

    /**
     * On a sheet of codes, the first try can take the marks of different QR codes for one. The
     * second try reads every three marks that fit each other.
     */
    private fun decode(reader: Reader, picture: BinaryBitmap): Result = try {
        reader.decode(picture, hints)
    } catch (error: Exception) {
        if (reader is QRCodeMultiReader) reader.decodeMultiple(picture, hints).first() else throw error
    }

    private fun codes(
        luma: Luma, binarizer: (LuminanceSource) -> Binarizer, place: (ResultPoint) -> ResultPoint,
    ): List<Sighting> = buildList {
        fun bitmap() = BinaryBitmap(binarizer(
            PlanarYUVLuminanceSource(luma.bytes, luma.width, luma.height, 0, 0, luma.width, luma.height, false)))
        var picture = bitmap()
        for (reader in readers) for (more in 1..MOST) {
            // With these hints an EAN-13 code that starts with 0 is a UPC-A code only if that is wanted.
            // ZXing also fails with an index error on some damaged codes.
            val (code, corners) = try {
                decode(reader, picture).let { it to corners(it, luma) }
            } catch (_: Exception) { break }
            add(Sighting(code.barcodeFormat.name.lowercase().replace("pdf_", "pdf"), code.text, corners.map(place)))
            luma.clear(corners)
            picture = bitmap()
        }
    }
}

private val RETAIL = mapOf(
    "ean_13" to BarcodeFormat.EAN_13, "ean_8" to BarcodeFormat.EAN_8,
    "upc_a" to BarcodeFormat.UPC_A, "upc_e" to BarcodeFormat.UPC_E)

/** Codes of one kind in one picture. */
private const val MOST = 4

private fun corners(code: Result, luma: Luma): List<ResultPoint> {
    // The PDF417 reader turns the picture counter-clockwise until it finds a code.
    val points = when ((code.resultMetadata?.get(ResultMetadataType.ORIENTATION) as? Int).takeIf { code.barcodeFormat == BarcodeFormat.PDF_417 }) {
        90 -> code.resultPoints.map { it?.run { ResultPoint(luma.width - y, x) } }
        180 -> code.resultPoints.map { it?.run { ResultPoint(luma.width - x, luma.height - y) } }
        270 -> code.resultPoints.map { it?.run { ResultPoint(y, luma.height - x) } }
        else -> code.resultPoints.asList()
    }
    val known = points.filterNotNull()
    val corners = when (code.barcodeFormat) {
        BarcodeFormat.QR_CODE -> square(code, known)
        // The corners of the whole code, or of its data where a guard was not found.
        BarcodeFormat.PDF_417 -> listOf(0, 2, 3, 1).mapNotNull { points[it] ?: points[it + 4] }
        // Counted the other way round.
        BarcodeFormat.DATA_MATRIX -> known.take(1) + known.drop(1).reversed()
        // Counted from the top right of the picture. The reader does not tell which side of the code is up.
        BarcodeFormat.AZTEC -> known.takeLast(1) + known.dropLast(1)
        else -> bars(luma, known.minBy { it.x }, known.maxBy { it.x }).let {
            // The reader starts with the first bars of the code, which are on the right when it is upside down.
            if (known.first().x < known.last().x) it else it.drop(2) + it.take(2)
        }
    }
    if (corners.size == 4) return corners
    val left = known.minOf { it.x }
    val right = known.maxOf { it.x }
    val top = known.minOf { it.y }
    val bottom = known.maxOf { it.y }
    return listOf(ResultPoint(left, top), ResultPoint(right, top), ResultPoint(right, bottom), ResultPoint(left, bottom))
}

/** The reader finds the centres of three marks, each 3.5 modules inside its corner, and often of a smaller fourth. */
private fun square(code: Result, points: List<ResultPoint>): List<ResultPoint> {
    val level = ErrorCorrectionLevel.valueOf(code.resultMetadata[ResultMetadataType.ERROR_CORRECTION_LEVEL].toString())
    // Only one version holds this number of data bytes.
    val version = (1..40).first {
        val version = Version.getVersionForNumber(it)
        version.totalCodewords - version.getECBlocksForLevel(level).totalECCodewords == code.rawBytes.size
    }
    val size = 17f + 4 * version
    val far = size - 3.5f
    val (bottom, corner, right) = points
    val fourth = points.getOrNull(3)
    val inner = if (fourth == null) far else size - 6.5f
    val at = floatArrayOf(0f, 0f, size, 0f, size, size, 0f, size)
    PerspectiveTransform.quadrilateralToQuadrilateral(
        3.5f, 3.5f, far, 3.5f, inner, inner, 3.5f, far,
        corner.x, corner.y, right.x, right.y,
        fourth?.x ?: (right.x + bottom.x - corner.x), fourth?.y ?: (right.y + bottom.y - corner.y),
        bottom.x, bottom.y,
    ).transformPoints(at)
    return List(4) { ResultPoint(at[2 * it], at[2 * it + 1]) }
}

/** The reader finds a linear code in one row. This follows its bars up and down to their ends. */
private fun bars(luma: Luma, left: ResultPoint, right: ResultPoint): List<ResultPoint> {
    val from = left.x.toInt().coerceIn(0, luma.width - 1)
    val to = right.x.toInt().coerceIn(from, luma.width - 1)
    val row = left.y.toInt().coerceIn(0, luma.height - 1)
    fun level(x: Int, y: Int) = if (x in 0 until luma.width) luma.bytes[y * luma.width + x].toInt() and 255 else 255
    val middle = ((from..to).minOf { level(it, row) } + (from..to).maxOf { level(it, row) }) / 2
    val dark = BooleanArray(to - from + 1) { level(from + it, row) < middle }
    /** The last row in one direction with the same bars, and how far the bars slant until there. */
    fun end(step: Int): Pair<Int, Int> {
        var last = row to 0
        var y = row + step
        while (y in 0 until luma.height && abs(y - last.first) <= 4) {
            val shift = (last.second - 2..last.second + 2).maxBy { by ->
                dark.indices.count { dark[it] == (level(from + it + by, y) < middle) }
            }
            val same = dark.indices.count { dark[it] == (level(from + it + shift, y) < middle) }
            if (same * 5 >= dark.size * 4) last = y to shift
            y += step
        }
        return last
    }
    val (top, above) = end(-1)
    val (bottom, below) = end(1)
    fun at(x: Int, y: Int) = ResultPoint(x.toFloat(), y.toFloat())
    return listOf(at(from + above, top), at(to + above, top), at(to + below, bottom + 1), at(from + below, bottom + 1))
}

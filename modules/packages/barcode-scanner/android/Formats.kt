package exact.modules.exact_barcode_scanner

import exact.android.ExactModuleContext

/** ZXing reads every kind of code that the package names. */
internal val FORMATS = listOf(
    "aztec", "codabar", "code_39", "code_93", "code_128", "data_matrix", "ean_8", "ean_13", "itf", "pdf417",
    "qr_code", "upc_a", "upc_e",
)

internal suspend fun getSupportedFormats(context: ExactModuleContext): List<String> = FORMATS

package exact.modules.exact_barcode_scanner

/** Decides which codes are new in the picture. */
internal class Sightings {
    private class Seen(val at: Long, val reported: Boolean)
    private val seen = HashMap<Pair<String, String>, Seen>()

    /** Makes every code new again. */
    fun forget() = seen.clear()

    /** The codes that were not in the picture in the last second before [now], in milliseconds. */
    fun arrivals(codes: List<Sighting>, now: Long): List<Sighting> {
        // The reader misses a code in some pictures.
        seen.values.removeAll { now - it.at > 1000 }
        return codes.filter { code ->
            val before = seen[code.format to code.value]
            // A linear code has little to check it with, so a second picture has to agree.
            val certain = code.format in CORRECTED || before != null && (before.reported || before.at < now)
            seen[code.format to code.value] = Seen(now, certain)
            certain && before?.reported != true
        }
    }
}

private val CORRECTED = setOf("aztec", "data_matrix", "pdf417", "qr_code")

package exact.android

/**
 * OpenType features as `Paint.setFontFeatureSettings` takes them. Text with letter spacing has no optional
 * ligatures (CSS Text 3 §7.2). Android turns them off by itself only above a spacing of 0.03 em.
 */
internal fun letterFeatures(tabularNums: Boolean, spaced: Boolean): String? = when {
    spaced -> if (tabularNums) "'tnum', 'liga' 0, 'clig' 0" else "'liga' 0, 'clig' 0"
    tabularNums -> "tnum"
    else -> null
}

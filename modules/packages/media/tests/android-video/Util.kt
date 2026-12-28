package android.util

data class Range<T : Comparable<T>>(val lower: T, val upper: T)

data class Size(val width: Int, val height: Int)

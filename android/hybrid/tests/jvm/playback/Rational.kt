package android.util

data class Rational(val numerator: Int, val denominator: Int) : Comparable<Rational> {
    override fun compareTo(other: Rational) =
        (numerator.toLong() * other.denominator).compareTo(other.numerator.toLong() * denominator)
}

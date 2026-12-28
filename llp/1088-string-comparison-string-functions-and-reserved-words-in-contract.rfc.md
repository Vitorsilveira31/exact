# LLP 1088: String comparison, string functions and reserved words in Contract

**Type:** RFC
**Status:** Stub; public text pending

It makes strings compare in UTF-16 code-unit order, adds `slice`, `replaceAll`, `toLowerCase` and `toUpperCase` as JavaScript defines them, bounded by the maximum string length, and reserves words only where a name is bound.

`firstGraphemes(text, n)` returns the first `n` extended grapheme clusters of the text without normalizing it. It is a function, not a method, because JavaScript's strings have no such method; it takes its noun from the `grapheme` granularity of `Intl.Segmenter`. `slice`, `length` and `indexOf` keep their UTF-16 offsets. A count of 0 or less, or NaN, gives the empty string, a fraction truncates, and a literal fraction is refused when the app compiles. The compiler and the native hosts share the text engine's boundary state and Unicode 18 properties (LLP 1186). A native app links the function only when its plan calls it. The web uses [`Intl.Segmenter`](https://tc39.es/ecma402/#segmenter-objects). A browser with an older Unicode version can cut a newer character or emoji sequence at another place; the native answer is the reference.

`text.normalize(form?)` is JavaScript's method: `"NFC"`, `"NFD"`, `"NFKC"` or `"NFKD"` of [UAX #15](https://www.unicode.org/reports/tr15/), `"NFC"` when omitted. The form is a literal, so a misspelled one is refused when the app compiles. The evaluator and constant folding use ICU4X's compiled Unicode 18 data, which a native app links only when its plan calls the function. The web calls the browser's method.

`foldAccents(text)` gives a key to match on: canonical decomposition with every nonspacing mark (`Mn`) removed and Hangul syllables as written. It has no locale and changes no case. Letters without a decomposition (`ß`, `ø`, `ł`) and compatibility forms stay. It is a function, because JavaScript's strings have no such method. It folds `が` to `か`, so an app names it only for the fields where that is wanted.

`graphemes(text)` lists the extended grapheme clusters of [UAX #29](https://www.unicode.org/reports/tr29/) as records `Grapheme { segment, index }`, the names of `Intl.Segmenter`'s segment data; `index` counts UTF-16 units, as `slice` does. Each cluster is a list step, so a long text needs a bound, as with `split`. `isIdeographic(text)` is true when a scalar of the text has Unicode's `Ideographic` property.

Its public text has not been written. Cite it by number, and do not rely on content it does not yet have.

//! Text functions over ICU4X's Unicode data. A product links the data of a function
//! only when its plan calls that function.
use alloc::{borrow::Cow, string::String};
use icu_normalizer::{ComposingNormalizerBorrowed, DecomposingNormalizerBorrowed};
use icu_properties::{
    props::{GeneralCategory, Ideographic},
    CodePointMapData, CodePointSetData,
};

/// A normalization form of UAX #15.
#[derive(Clone, Copy)]
pub enum Form {
    Nfc,
    Nfd,
    Nfkc,
    Nfkd,
}

impl Form {
    pub fn from_name(name: &str) -> Option<Self> {
        Some(match name {
            "NFC" => Self::Nfc,
            "NFD" => Self::Nfd,
            "NFKC" => Self::Nfkc,
            "NFKD" => Self::Nfkd,
            _ => return None,
        })
    }
}

/// JavaScript's `normalize(form)`, or `None` when the result would pass `max_bytes` of
/// UTF-8 (LLP 1088 D2).
pub fn normalize(text: &str, form: Form, max_bytes: usize) -> Option<Cow<'_, str>> {
    if text.is_ascii() {
        return (text.len() <= max_bytes).then_some(Cow::Borrowed(text));
    }
    let composed = |n: ComposingNormalizerBorrowed<'static>| {
        collect_bounded(n.normalize_iter(text.chars()), max_bytes)
    };
    let decomposed = |n: DecomposingNormalizerBorrowed<'static>| {
        collect_bounded(n.normalize_iter(text.chars()), max_bytes)
    };
    match form {
        Form::Nfc => composed(ComposingNormalizerBorrowed::new_nfc()),
        Form::Nfkc => composed(ComposingNormalizerBorrowed::new_nfkc()),
        Form::Nfd => decomposed(DecomposingNormalizerBorrowed::new_nfd()),
        Form::Nfkd => decomposed(DecomposingNormalizerBorrowed::new_nfkd()),
    }
    .map(Cow::Owned)
}

/// `foldAccents(text)`: `text` in NFD with every nonspacing mark (`Mn`) removed and Hangul
/// syllables left as written, or `None` when that would pass `max_bytes` of UTF-8 (LLP 1088).
pub fn fold_accents(text: &str, max_bytes: usize) -> Option<Cow<'_, str>> {
    if text.is_ascii() {
        return (text.len() <= max_bytes).then_some(Cow::Borrowed(text));
    }
    let nfd = DecomposingNormalizerBorrowed::new_nfd();
    let category = CodePointMapData::<GeneralCategory>::new();
    let hangul = |c: char| ('\u{ac00}'..='\u{d7a3}').contains(&c);
    // A syllable neither decomposes nor reorders, so each run between syllables folds alone.
    let folded = text.split_inclusive(hangul).flat_map(|piece| {
        let syllable = piece.chars().next_back().filter(|&c| hangul(c));
        let run = &piece[..piece.len() - syllable.map_or(0, char::len_utf8)];
        nfd.normalize_iter(run.chars())
            .filter(|&c| category.get(c) != GeneralCategory::NonspacingMark)
            .chain(syllable)
    });
    collect_bounded(folded, max_bytes).map(Cow::Owned)
}

/// Whether a scalar of `text` has Unicode's `Ideographic` property (LLP 1088).
pub fn is_ideographic(text: &str) -> bool {
    let set = CodePointSetData::new::<Ideographic>();
    !text.is_ascii() && text.chars().any(|c| set.contains(c))
}

fn collect_bounded(chars: impl Iterator<Item = char>, max_bytes: usize) -> Option<String> {
    let mut out = String::new();
    for c in chars {
        if out.len() + c.len_utf8() > max_bytes {
            return None;
        }
        out.push(c);
    }
    Some(out)
}

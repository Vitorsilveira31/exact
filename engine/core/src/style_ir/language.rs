//! The language that a text inherits from the nearest `lang`, which is no style of its own.

/// A BCP 47 tag of up to 11 bytes, followed by zeros. All zeros leave the language unspecified,
/// which differs from an absent declaration: a text without one inherits its parent's.
/// A product whose plan declares no language keeps nothing here.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Language(#[cfg(exact_text_language)] [u8; 11]);

/// Whether a text's language is linked.
pub const TEXT_LANGUAGE: bool = cfg!(exact_text_language);

impl Language {
    pub fn new(_tag: [u8; 11]) -> Self {
        Self(
            #[cfg(exact_text_language)]
            _tag,
        )
    }

    pub fn bytes(self) -> [u8; 11] {
        #[cfg(exact_text_language)]
        return self.0;
        #[cfg(not(exact_text_language))]
        [0; 11]
    }
}

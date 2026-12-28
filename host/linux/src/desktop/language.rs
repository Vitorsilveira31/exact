//! The person's languages, which choose a translated app's table (LLP 1231.000 D30).
use exact_core_engine::CoreEngine;
use exact_origin_state::time::posix_locales;

/// Give a session the person's languages before its first page opens.
pub(crate) fn tell<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>(
    engine: &mut CoreEngine<DATA, EDITS, ROUTES, SELECT>,
) {
    let localized = engine.plan().locale.is_some();
    let (locale, format, languages) = posix_locales(localized, |key| std::env::var(key).ok());
    engine.update_host_facts(|facts| {
        facts.preferred_languages = languages;
        facts.resolved_locale.clone_from(&locale);
        facts.locale = locale;
        facts.format_locale = format;
    });
}

#[cfg(all(test, feature = "origin"))]
#[path = "../../tests/desktop/language.rs"]
pub(in crate::desktop) mod tests;

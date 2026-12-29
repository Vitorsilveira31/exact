use super::{aria_words, media, tags, PropId};

/// A prop whose authored literal can change validation or the emitted value.
#[derive(Clone, Copy, PartialEq, Eq)]
pub(crate) enum PropSyntax {
    Value,
    Atoms,
    ImageHint(&'static [&'static str]),
    Words(&'static [&'static str], &'static str),
    AriaWords(&'static str, &'static [&'static str]),
    GlassGroup,
    IntersectMargin,
    Symbol,
    Material,
    Role,
    Target,
    StatusBarStyle,
    Detent,
    ParagraphDirs,
    SplitWidth,
    Integer,
    AriaBool,
    Media(media::Literal),
}

pub(crate) fn prop_syntax(name: &str, prop: PropId) -> PropSyntax {
    if let Some((allowed, _)) = prop.image_hint() {
        return PropSyntax::ImageHint(allowed);
    }
    if let Some((attr, words)) = aria_words(prop) {
        return PropSyntax::AriaWords(attr, words);
    }
    if let Some(kind) = media::literal(name) {
        return PropSyntax::Media(kind);
    }
    match prop {
        PropId::TabBarMinimize => PropSyntax::Words(&["automatic", "never", "on-scroll-down", "on-scroll-up"], "`tab-bar-minimize` takes \"automatic\", \"never\", \"on-scroll-down\" or \"on-scroll-up\""),
        PropId::StatusBarAnimation => PropSyntax::Words(&["none", "fade"], "`status-bar-animation` takes \"none\" or \"fade\""),
        // @ref LLP 1115.000 D5.2 — no bar is something a route says, in one word.
        PropId::NavigationBar => PropSyntax::Words(&["none", "auto", "transparent", "clear", "opaque"], "`navigationBar` takes \"none\" (this route shows no navigation bar: a full-bleed screen that draws its own way back), \"transparent\" (the bar drawn clear at the top of the route's scroller, whose content starts under it: a full-bleed picture), \"clear\" (no background behind the bar's title and buttons, also while the page scrolls), \"opaque\" (a background also at the top of the page) or \"auto\" (the platform's bar, the default)"),
        // A sheet's grabber, said or left to the platform (LLP 1115 §2).
        PropId::NavigationGrabber => PropSyntax::Words(&["visible", "hidden", "auto"], "`navigationGrabber` takes \"visible\", \"hidden\" or \"auto\" (the default: the platform's, a grabber on a sheet with several detents)"),
        PropId::NavigationFullSizeContent => PropSyntax::Words(&["true", "false"], "`navigationFullSizeContent` takes \"true\" (on Android the sheet's tallest stop starts at the top of the screen, behind the status bar) or \"false\" (the default)"),
        // @ref LLP 1115.000 D5.5 — the ways the navigation root offers now.
        PropId::NavigationHistory => PropSyntax::Words(&["back forward", "back", "forward", "none"], "`navigationHistory` takes \"back forward\" (the default: Back and Forward, wherever the router has somewhere to go), \"back\", \"forward\" or \"none\", the ways through history the navigation root offers now"),
        // LLP 1115 D6, LLP 1252 D3.
        PropId::ReturnPresses => PropSyntax::Words(&["descendants", "none", "default"], "`-exact-return-presses` takes \"descendants\" or \"none\" on a container, or \"default\" on one alert or header button"),
        PropId::NavigationBackDisplay => PropSyntax::Words(&["automatic", "text"], "`navigationBackDisplay` takes \"text\" (the title of the control that `navigationBack` names) or \"automatic\" (the system's chevron)"),
        PropId::TabPlacement => PropSyntax::Words(&["separate"], "`tabPlacement` takes \"separate\". Leave it out for the system's own placement"),
        PropId::VisibilityPriority => PropSyntax::Words(&["low", "standard", "high"], r#"`-exact-visibility-priority` takes "low", "standard" or "high""#),
        PropId::BarAxis => PropSyntax::Words(&["automatic", "horizontal-only", "vertical-preferred"], "`-exact-bar-axis` takes \"automatic\", \"horizontal-only\" or \"vertical-preferred\""),
        PropId::ButtonRole => PropSyntax::Words(&["close", "cancel", "confirm"], "`-exact-button-role` takes \"close\", \"cancel\" or \"confirm\""),
        PropId::AppRegion => PropSyntax::Words(&["drag", "no-drag"], "`app-region` takes \"drag\" or \"no-drag\""),
        PropId::Severity => PropSyntax::Words(&["critical"], "`-exact-severity` takes \"critical\""),
        PropId::TransferEffect => PropSyntax::Words(&["copy", "move"], "`effectAllowed` takes \"copy\" (the default) or \"move\""),
        PropId::Alpha => PropSyntax::Words(&["stacked"], "`alpha` takes \"stacked\""),
        PropId::SearchBarPlacement => PropSyntax::Words(&["automatic", "stacked"], "`searchBarPlacement` takes \"stacked\" (the field has a row of its own below the title) or \"automatic\" (the default)"),
        PropId::SearchScopeActivation => PropSyntax::Words(&["text-entry"], "`searchScopeActivation` takes \"text-entry\". Without it, the scopes appear with the search"),
        PropId::WritingSuggestions => PropSyntax::Words(&["true", "false"], "`writingsuggestions` takes true or false"),
        PropId::TextAxis => PropSyntax::Words(&["vertical"], "`-exact-text-axis` takes \"vertical\""),
        PropId::FocusGuide => PropSyntax::Words(&["auto"], "`focusGuide` takes \"auto\""),
        PropId::MenuOrder => PropSyntax::Words(&["fixed", "priority", "automatic"], "`menuOrder` takes \"fixed\" (the rows as written, wherever the menu opens), \"priority\" (the first row nearest the finger) or \"automatic\" (the default: the platform's order, which on iOS shows a menu that opens upward last row first)"),
        PropId::Wakelock => PropSyntax::Words(&["screen", "none"], "`wakelock` takes \"screen\" (the display stays awake while this element is displayed) or \"none\" (the default)"),
        PropId::Screencapture => PropSyntax::Words(&["none"], "`screencapture` takes \"none\" (screenshots and recordings leave the window out while this element is displayed). Without the attribute they show it"),
        PropId::Orientationlock => PropSyntax::Words(&["portrait", "landscape", "portrait-primary", "portrait-secondary", "landscape-primary", "landscape-secondary", "natural", "any", "current", "none"], "`orientationlock` takes a Screen Orientation API lock type (\"portrait\", \"landscape\", \"portrait-primary\", \"portrait-secondary\", \"landscape-primary\", \"landscape-secondary\", \"natural\", \"any\"), \"current\" (the orientation the window has when the lock begins) or \"none\" (the default)"),
        PropId::AccessibilityLive => PropSyntax::Words(&["off", "polite", "assertive"], "`aria-live` takes \"off\", \"polite\" or \"assertive\""),
        PropId::AccessibilitySpeakAs => PropSyntax::Words(&["normal", "spell-out", "literal-punctuation"], "`speak-as` takes \"normal\", \"spell-out\" or \"literal-punctuation\""),
        PropId::Atoms => PropSyntax::Atoms,
        PropId::Markup => PropSyntax::Words(&["markdown", "none"], "`markup` is \"markdown\" or \"none\""),
        PropId::GlassGroup => PropSyntax::GlassGroup,
        PropId::IntersectMargin => PropSyntax::IntersectMargin,
        PropId::ImageSource | PropId::TipImage => PropSyntax::Symbol,
        PropId::BackgroundMaterial => PropSyntax::Material,
        PropId::AccessibilityRole => PropSyntax::Role,
        PropId::Target => PropSyntax::Target,
        PropId::StatusBarStyle => PropSyntax::StatusBarStyle,
        PropId::NavigationDetent => PropSyntax::Detent,
        PropId::ParagraphDirs => PropSyntax::ParagraphDirs,
        PropId::NavigationSplit => PropSyntax::SplitWidth,
        _ if tags::prop_ty(prop) == tags::PropTy::Int => PropSyntax::Integer,
        _ if name.starts_with("aria-") && tags::prop_ty(prop) == tags::PropTy::Bool => PropSyntax::AriaBool,
        _ => PropSyntax::Value,
    }
}

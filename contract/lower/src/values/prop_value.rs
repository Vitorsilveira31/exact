//! The check of an attribute's literal value against what its property takes.
use super::*;

/// An ARIA state whose value is a word: the words it takes. When the first
/// two are `true` and `false` it also takes a bool, written as one of them.
pub(crate) fn aria_words(prop: PropId) -> Option<(&'static str, &'static [&'static str])> {
    Some(match prop {
        PropId::AccessibilityPressed => ("aria-pressed", &["true", "false", "mixed"]),
        PropId::AccessibilityInvalid => ("aria-invalid", &["true", "false", "grammar", "spelling"]),
        PropId::AccessibilityHasPopup => (
            "aria-haspopup",
            &["true", "false", "menu", "listbox", "tree", "grid", "dialog"],
        ),
        PropId::AccessibilityCurrent => (
            "aria-current",
            &["true", "false", "page", "step", "location", "date", "time"],
        ),
        PropId::AccessibilitySort => ("aria-sort", &["ascending", "descending", "none", "other"]),
        _ => return None,
    })
}
pub(crate) fn aria_takes_bool(words: &[&str]) -> bool {
    words.starts_with(&["true", "false"])
}
/// An ARIA state that is a bool, written as the WAI-ARIA token: `aria-hidden="true"` is
/// `aria-hidden=true` (WAI-ARIA 1.2 §8.2, "true/false"). Not an HTML boolean attribute, whose
/// `disabled="false"` would mean present.
pub(crate) fn aria_bool_literal(value: &Expr) -> Option<Expr> {
    match value {
        Expr::Some(inner, span) => aria_bool_literal(inner).map(|v| Expr::Some(Box::new(v), *span)),
        Expr::Str(s, span) if s == "true" || s == "false" => Some(Expr::Bool(s == "true", *span)),
        _ => None,
    }
}
/// HTML's enumerated attributes with a Boolean IDL attribute.
pub(crate) fn bool_words(prop: PropId) -> Option<(&'static str, &'static str)> {
    match prop {
        PropId::Spellcheck | PropId::WritingSuggestions => Some(("true", "false")),
        PropId::Autocorrect => Some(("on", "off")),
        _ => None,
    }
}
/// Whether a literal `target` is HTML's (empty, or `_blank`, `_self`,
/// `_parent`, `_top`, matched ASCII case-insensitively) or a name an author
/// may give a window: not starting with `_`, and not `window-<n>`.
fn target_literal(s: &str) -> bool {
    if let Some(rest) = s.strip_prefix('_') {
        return ["blank", "self", "parent", "top"]
            .iter()
            .any(|k| rest.eq_ignore_ascii_case(k));
    }
    !s.strip_prefix("window-")
        .is_some_and(|n| !n.is_empty() && n.bytes().all(|b| b.is_ascii_digit()))
}
/// A prop attribute's value by the prop's type: text for most, a bool for
/// `disabled`, a whole number for `aria-level`, either for [`bool_words`].
pub(crate) fn check_prop_value(
    cx: &crate::cx::LowerCx,
    name: &str,
    value: &Expr,
    span: Span,
    prop: PropId,
    ty: &Ty,
) -> Result<(), LowerError> {
    let syntax = prop_syntax(name, prop);
    if let PropSyntax::Media(kind) = syntax {
        media::check(kind, name, value, span)?;
    }
    if prop == PropId::SafeAreaExtend
        && !matches!(value, Expr::Str(s, _) if exact_kernel_style::Direction::Ltr.image_edges(s).is_some())
    {
        return err("lower-attr-value", "`-exact-safe-area-extend` takes a literal list of distinct edges (top, end, bottom, start) or none", span);
    }
    if prop == PropId::Screenbrightness && !super::share(value) {
        return err(
            "lower-attr-value",
            "`screenbrightness` takes a number from 0 (the dimmest) to 1 (the brightest)",
            span,
        );
    }
    if let PropSyntax::ImageHint(allowed) = syntax {
        crate::images::check_value(prop, allowed, value, span)?;
    }
    if syntax == PropSyntax::Role {
        crate::roles::check(value)?;
    }
    let ty = crate::roles::widget_value(prop, value, ty)?;
    let want = tags::prop_ty(prop);
    if prop == PropId::Popover
        && matches!(ty, Ty::Option(inner) if matches!(**inner, Ty::String | Ty::Enum(_) | Ty::Unknown))
    {
        return Ok(());
    }
    // @ref LLP 1030.004 D1 — HTML's keywords, in any case, or a window's
    // name. `window-<n>` is the agent's label for an unnamed window.
    if let (PropSyntax::Target, Expr::Str(s, _)) = (syntax, value) {
        if !target_literal(s) {
            return err(
                "lower-attr-value",
                format!(
                    "`target` accepts {}; given \"{s}\"",
                    vocab::accepts(prop).unwrap()
                ),
                span,
            );
        }
    }
    if syntax == PropSyntax::StatusBarStyle
        && matches!(value, Expr::Str(s, _) if !matches!(s.as_str(), "light-content" | "dark-content" | "auto"))
    {
        return err(
            "lower-attr-value",
            "`status-bar-style` takes \"light-content\" (light text, for a dark surface), \"dark-content\" or \"auto\"",
            span,
        );
    }
    // @ref LLP 1075.003 §9.11 — a sheet's resting heights: UIKit's two named
    // detents, CSS's `fit-content`, a positive point height, or a percentage
    // of the sheet's maximum (§9.13).
    if syntax == PropSyntax::Detent {
        if let Expr::Str(s, _) = value {
            use exact_kernel_style::detents::{validate, Error};
            match validate(s) {
                Ok(()) => {}
                Err(Error::Word(word)) => return err(
                    "lower-attr-value",
                    format!(
                        "`navigationDetent` accepts {}; given \"{word}\"",
                        vocab::accepts(prop).unwrap()
                    ),
                    span,
                ),
                Err(Error::Fit) => return err(
                    "lower-attr-value",
                    format!("`navigationDetent` accepts {}: a content height can pass any other detent, and UIKit's go from shortest to tallest; given \"{s}\"", vocab::accepts(prop).unwrap()),
                    span,
                ),
                Err(Error::Order(word)) => return err(
                    "lower-attr-value",
                    format!("`navigationDetent`'s heights go from shortest to tallest on every screen, as UIKit takes them; a point height and a share of the screen (`medium`, half, or a percentage) cross on some screen, so use one kind, each taller than the one before, with `large` last; given \"{word}\" in \"{s}\""),
                    span,
                ),
            }
        }
    }
    // @ref LLP 1045 D11 — HTML's `dir` words, one per source line; a literal,
    // which never sends new words, says one for every line. The literal's
    // place is the error's: through a component's prop, the caller's.
    if syntax == PropSyntax::ParagraphDirs {
        if let Some(s) = constant_text(value) {
            let span = value.span();
            if let Some(word) = s
                .split_ascii_whitespace()
                .find(|w| !matches!(*w, "ltr" | "rtl" | "auto"))
            {
                return err(
                    "lower-attr-value",
                    format!(
                        "`paragraphDirs` accepts {}; given \"{word}\"",
                        vocab::accepts(prop).unwrap()
                    ),
                    span,
                );
            }
            if s.split_ascii_whitespace().nth(1).is_some() {
                return err(
                    "lower-paragraph-dirs-literal",
                    format!("a literal `paragraphDirs` says one word, which every line takes: it never sends new words, so a list written here drifts from its lines with the first edit; bind a list the app derives from the value, `paragraphDirs=dirs`, one word per source line; given \"{s}\""),
                    span,
                );
            }
        }
    }
    // @ref LLP 1116.004 D1.2, LLP 1116.006 D2 — a stack's split on a wide window: off, or the list column's
    // width; or, on a box in the root route, the detail pane's placeholder.
    if syntax == PropSyntax::SplitWidth && matches!(value, Expr::Str(s, _) if s == "split") {
        return err(
            "lower-attr-value",
            r#"`navigationSplit="split"` needs the keyed pane of a root route in a `stack` loop under a navigation `main` with `navigationBack`. Declare `split` on the parent route to use a different view structure."#,
            span,
        );
    }
    if syntax == PropSyntax::SplitWidth
        && matches!(value, Expr::Str(s, _) if !matches!(s.as_str(), "none" | "collapsed" | "placeholder") && !s.parse::<f64>().is_ok_and(|w| w.is_finite() && w > 0.0))
    {
        return err(
            "lower-attr-value",
            "`navigationSplit` takes \"none\" (the stack pushes on a wide window too) or the list column's width, a positive number, on the root route; \"collapsed\" on a pane of a split route, to hide its column; or \"placeholder\" on a box in it, which the detail pane shows while nothing is selected",
            span,
        );
    }
    // A prop that takes one of a few words, and what its refusal says.
    if let (PropSyntax::Words(allowed, why), Expr::Str(s, _)) = (syntax, value) {
        if !allowed.contains(&s.as_str()) {
            return err("lower-attr-value", why, span);
        }
    }
    if let (
        PropId::TransferEffect
        | PropId::BarAxis
        | PropId::VisibilityPriority
        | PropId::NavigationBackDisplay,
        PropSyntax::Words(allowed, why),
    ) = (prop, syntax)
    {
        let mut words = Vec::new();
        string_leaves(value, &mut words);
        if let Some((_, at)) = words.into_iter().find(|(word, _)| !allowed.contains(word)) {
            return err("lower-attr-value", why, at);
        }
    }
    // @ref LLP 1053.000 D4 — a material is a name in the schema's table, or
    // `none`, no material; each string a computed value can take is one.
    if syntax == PropSyntax::Material {
        let mut leaves = Vec::new();
        string_leaves(value, &mut leaves);
        for (name, at) in leaves {
            if name != "none" && exact_kernel_style::generated::material(name).is_none() {
                return err(
                    "lower-attr-value",
                    format!(
                        "`backgroundMaterial=\"{name}\"` is not a material; materials: {}, or `none` for no material",
                        exact_kernel_style::generated::MATERIALS.join(", ")
                    ),
                    if matches!(value, Expr::Str(..)) { span } else { at },
                );
            }
        }
    }
    if prop == PropId::AccessibilityActivationPoint {
        let mut leaves = Vec::new();
        string_leaves(value, &mut leaves);
        for (point, at) in leaves {
            if exact_kernel_style::activation_point::parse(point).is_none() {
                return err(
                    "lower-attr-value",
                    format!("`{name}=\"{point}\"` is not a point. Write a distance from the left edge and one from the top edge, such as \"80% 50%\"."),
                    if matches!(value, Expr::Str(..)) { span } else { at },
                );
            }
        }
    }
    if prop == PropId::ImageSource {
        symbols::check(cx, value, span)?;
    }
    if syntax == PropSyntax::Integer {
        if let Some(number) = numeric_literal(value) {
            if !whole_i64(number) {
                return err(
                    "lower-attr-value",
                    format!(
                        "`{name}` takes a whole number in the signed 64-bit range; given {number}"
                    ),
                    span,
                );
            }
        }
    }
    // ARIA's word-valued states (`aria-pressed`'s `mixed`), or a bool.
    if let PropSyntax::AriaWords(attr, words) = syntax {
        let takes_bool = aria_takes_bool(words);
        if matches!(value, Expr::Str(s, _) if !words.contains(&s.as_str())) {
            let (last, rest) = words.split_last().unwrap();
            let rest: Vec<String> = rest.iter().map(|w| format!("\"{w}\"")).collect();
            let bool = if takes_bool { "a bool or " } else { "" };
            return err(
                "lower-attr-value",
                format!("`{attr}` takes {bool}{} or \"{last}\"", rest.join(", ")),
                span,
            );
        }
        if takes_bool && matches!(ty, Ty::Bool) {
            return Ok(());
        }
    }
    if bool_words(prop).is_some() && matches!(ty, Ty::Bool) {
        return Ok(());
    }
    let ok = matches!(
        (want, ty),
        (_, Ty::Unknown)
            | (tags::PropTy::Str, Ty::String | Ty::Enum(_))
            | (tags::PropTy::Bool, Ty::Bool)
            | (tags::PropTy::Int | tags::PropTy::Float, Ty::Number)
    ) || (matches!(prop, PropId::Text | PropId::NavigationKey)
        && matches!(ty, Ty::Number));
    if !ok && prop == PropId::Datetime {
        return err(
            "lower-time-instant",
            crate::live_time::INSTANT_REFUSAL,
            span,
        );
    }
    if !ok {
        return err(
            "lower-attr-type",
            format!(
                "`{}` takes {}; this expression is `{}`{}",
                name,
                match want {
                    tags::PropTy::Str => "a string",
                    tags::PropTy::Bool => "a bool",
                    tags::PropTy::Int => "a whole number",
                    tags::PropTy::Float => "a number",
                },
                ty,
                match (want, ty) {
                    (tags::PropTy::Str, Ty::Id(..)) => ". Use `formatId(...)` to display the ID",
                    (tags::PropTy::Str, Ty::Number | Ty::Bool) => {
                        ": interpolate it in a template, `${…}`, or write `x.toString()`"
                    }
                    _ => "",
                }
            ),
            span,
        );
    }
    Ok(())
}

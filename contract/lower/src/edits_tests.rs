use super::*;

fn lead(attr: &str, text: &str) -> Option<String> {
    role_hint(text, true).map(|e| e.lead(attr, text))
}

#[test]
fn a_near_role_is_named_by_its_spelling() {
    for (written, role) in [
        (
            "-exact-system-grouped-background",
            "-exact-grouped-background",
        ),
        ("-exact-system-fill", "-exact-fill"),
        ("-exact-system-background", "-exact-background"),
        ("-apple-system-fill", "-exact-fill"),
        ("-exact-secondary-labels", "-exact-secondary-label"),
        ("-exact-canvas", "Canvas"),
        ("-exact-system-gray6", "-exact-system-gray"),
    ] {
        let message = lead("background-color", written).unwrap();
        assert!(
            message.starts_with(&format!("write `background-color=\"{role}\"`:")),
            "{written}: {message}"
        );
    }
}

#[test]
fn the_tint_words_are_the_accent() {
    for written in ["-exact-tint", "-exact-accent", "-exact-tint-color"] {
        let message = lead("color", written).unwrap();
        assert!(
            message.starts_with("write `color=\"AccentColor\"`, the accent:"),
            "{written}: {message}"
        );
    }
    let wash = lead("background-color", "-exact-tint-background").unwrap();
    assert!(
        wash.starts_with("write `background-color=\"AccentColor\"` for the full accent, or `\"Highlight\"` for a tinted wash:"),
        "{wash}"
    );
}

#[test]
fn a_word_in_a_longer_value_is_replaced_in_place() {
    let message = lead("border", "1px solid -exact-tint").unwrap();
    assert!(
        message.starts_with("write `border=\"1px solid AccentColor\"`"),
        "{message}"
    );
    let message = lead("color", "light-dark(-exact-tint, #fff)").unwrap();
    assert!(
        message.starts_with("write `color=\"light-dark(AccentColor, #fff)\"`"),
        "{message}"
    );
}

#[test]
fn a_valid_role_a_function_and_a_non_colour_are_not_edited() {
    assert!(role_hint("-exact-system-red", true).is_none());
    assert!(role_hint("-exact-platform-color(ios tintColor, #fff)", true).is_none());
    assert!(role_hint("var(--exact-label, red)", true).is_none());
    // `-exact-` begins a corner shape and a font too.
    assert!(role_hint("-exact-continuous", false).is_none());
    // A bare role is a hint wherever it stands.
    assert!(role_hint("secondary-label", false).is_some());
}

/// A quoted `line-height="28"` is not sent to the bare 28, which is 28 times the font
/// size; a ratio is.
#[test]
fn a_quoted_line_height_in_points_is_sent_to_px() {
    let edit = |text: &str| {
        let error = StyleValueError::WrongKind {
            style: StyleId::LineHeight,
            expected: "a number or a length",
        };
        let value = Expr::Str(text.into(), contract_syntax::Span::default());
        value_edit("line-height", &value, &[StyleId::LineHeight], &error)
    };
    assert_eq!(
        edit("28").as_deref(),
        Some("write `line-height=\"28px\"` for 28 points: a bare `line-height=28` is 28 times the font size, as in CSS")
    );
    assert_eq!(
        edit("1.4").as_deref(),
        Some("write `line-height=1.4`: a number is written without quotes")
    );
}

#[test]
fn a_role_nothing_is_near_sends_to_the_list() {
    let message = lead("color", "-exact-text").unwrap();
    assert_eq!(
        message,
        "choose a role (the roles: `contract vocab color`): `-exact-text` is not one"
    );
}

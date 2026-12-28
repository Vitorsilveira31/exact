use super::*;

fn tokens() -> Vec<(String, String)> {
    vec![
        ("duration.fast".into(), "150ms".into()),
        (
            "easing.standard".into(),
            "cubic-bezier(0.2, 0, 0, 1)".into(),
        ),
    ]
}

#[test]
fn a_dotted_token_is_written_wherever_it_stands() {
    let t = tokens();
    let got = |s: &str| text(s, &t, (false, false), &mut None).map(|(s, _)| s);
    assert_eq!(
        got("opacity duration.fast easing.standard").as_deref(),
        Some("opacity 150ms cubic-bezier(0.2, 0, 0, 1)")
    );
    assert_eq!(
        got("duration.fast opacity").as_deref(),
        Some("150ms opacity")
    );
    assert_eq!(
        got("a 1s, b duration.fast").as_deref(),
        Some("a 1s, b 150ms")
    );
    // A quoted name, a longer word and a time are left as written.
    assert_eq!(got("'duration.fast' 1s"), None);
    assert_eq!(got("duration.fast2 1s"), None);
    assert_eq!(got("opacity 1.5s"), None);
}

#[test]
fn a_word_touching_a_hole_is_no_whole_word() {
    let t = tokens();
    assert_eq!(text("duration.fast 1s", &t, (true, false), &mut None), None);
    assert_eq!(
        text("opacity duration.fast", &t, (false, true), &mut None),
        None
    );
    // A quote a hole's text left open closes here: what follows is read.
    let mut quote = Some('\'');
    assert_eq!(
        text("' duration.fast", &t, (true, false), &mut quote)
            .map(|(s, _)| s)
            .as_deref(),
        Some("' 150ms")
    );
    assert_eq!(quote, None);
    assert_eq!(
        text(" duration.fast ", &t, (true, true), &mut None)
            .map(|(s, _)| s)
            .as_deref(),
        Some(" 150ms ")
    );
}

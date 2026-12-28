use super::*;

#[test]
fn a_param_is_a_whole_word_outside_quotes_fragments_and_holes() {
    let names = |t: &str, glued| {
        found(t, glued, None)
            .0
            .into_iter()
            .map(|(_, _, n)| n)
            .collect::<Vec<_>>()
    };
    assert_eq!(
        names(
            "color-mix(in oklab, param.fill 88%, x.param.fill) param.fill.y",
            (false, false)
        ),
        ["fill"]
    );
    assert_eq!(
        names("param.f123abcde.App.ink", (false, false)),
        ["f123abcde.App.ink"]
    );
    for dotted in [
        "https://param.example.com/icon.png",
        "param.f123abcd.App.ink",
        "param.f123abcdg.App.ink",
        "param.f123abcde.App",
        "param.f123abcde..ink",
        "param.f123abcde.App.ink.extra",
    ] {
        assert!(names(dotted, (false, false)).is_empty(), "{dotted}");
    }
    assert!(names("\"param.fill\", system-ui", (false, false)).is_empty());
    assert!(names("url(#param.fill)", (false, false)).is_empty());
    assert!(names("param.fill", (true, false)).is_empty());
    assert!(names("x param.fill", (false, true)).is_empty());
    // A template's text after `"${face} ` is still inside the quote.
    assert!(found("param.fill\", x", (true, false), Some('"'))
        .0
        .is_empty());
    assert_eq!(found("\"${", (false, true), None).1, Some('"'));
    let named = |n: &str| (n == "fill").then(|| "T".to_string());
    let mut bad = Vec::new();
    assert_eq!(
        written("a param.fill b param.nope", PLAIN, &named, &mut bad),
        "a T b param.nope"
    );
    assert_eq!(bad, ["nope"]);
}

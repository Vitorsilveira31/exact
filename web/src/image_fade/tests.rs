const PHOTO: &str = "https://example.com/a.png";

fn image(source: &str, more: &str) -> String {
    format!(
        "component App:\n  state photo = \"{PHOTO}\"\n  view:\n    column:\n      image {source} width=40 height=40 alt=\"Photo\" {more}\n"
    )
}

#[test]
fn only_a_page_with_a_stand_in_or_a_fade_brings_the_script() {
    let literal = format!("\"{PHOTO}\"");
    let both = "placeholder=\"data:image/gif;base64,R0lGODlhAQABAAAAACw=\" fadeDuration=250";
    let html = crate::expr_tests::build(&image(&literal, both)).unwrap();
    assert!(
        html.contains(
            " data-exact-image-placeholder=\"data:image/gif;base64,R0lGODlhAQABAAAAACw=\""
        ),
        "{html}"
    );
    assert!(html.contains(" data-exact-image-fade=\"250\""), "{html}");
    assert!(html.contains("backgroundOrigin"));
    // A page that never changes needs no watch for new images.
    assert!(!html.contains("MutationObserver"));
    for more in [
        "placeholder=\"https://example.com/b.png\"",
        "fadeDuration=250",
    ] {
        let html = crate::expr_tests::build(&image(&literal, more)).unwrap();
        assert!(html.contains("backgroundOrigin"), "{more}");
    }
    let plain = crate::expr_tests::build(&image(&literal, "")).unwrap();
    assert!(!plain.contains("data-exact-image-") && !plain.contains("backgroundOrigin"));
}

#[test]
fn a_stand_in_takes_the_addresses_that_a_picture_takes() {
    let bad = image("photo", "placeholder=\"javascript:alert(1)\"");
    let error = crate::expr_tests::build(&bad).unwrap_err().to_string();
    assert!(error.contains("javascript"), "{error}");
}

#[test]
fn an_embedded_module_stops_watching_when_it_ends() {
    let source = image("photo", "fadeDuration=250");
    let (_dir, mut request) = crate::regressions_tests::fixture(&source);
    request.development = false;
    let built = crate::build_embed(&request, &Default::default());
    assert_eq!(built.exit_code, 0, "{:?}", built.findings);
    let module = std::fs::read_to_string(request.out.join("index.js")).unwrap();
    let watch = module.find("new MutationObserver(find)").expect(&module);
    assert!(
        module[watch..].contains("'abort',()=>{images.disconnect();near.disconnect();}"),
        "{module}"
    );
}

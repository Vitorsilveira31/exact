use super::*;

#[test]
fn an_origin_is_the_literal_head_of_the_url() {
    // A URL that is its origin alone ends the authority at its end.
    assert_eq!(
        origin("https://api.example.com"),
        Ok("https://api.example.com".into())
    );
    assert_eq!(
        origin("http://127.0.0.1:8080"),
        Ok("http://127.0.0.1:8080".into())
    );
    assert_eq!(
        origin("https://API.example.com/v1/{id}"),
        Ok("https://api.example.com".into())
    );
    assert_eq!(
        origin("https://api.example.com:443/x"),
        Ok("https://api.example.com".into())
    );
    assert_eq!(
        origin("http://127.0.0.1:8080/x?q={q}"),
        Ok("http://127.0.0.1:8080".into())
    );
    assert_eq!(origin("http://[::1]:80/x"), Ok("http://[::1]".into()));
    assert!(origin("https://{host}/x").is_err());
    assert!(origin("https://api.example.com{path}").is_err());
    assert!(origin("ftp://example.com/x").is_err());
    assert!(origin("https://user@example.com/x").is_err());
    assert!(origin("/relative").is_err());
}

#[test]
fn a_serving_grant_accepts_only_a_root_relative_path() {
    assert_eq!(
        grant("/api/{id}", true).unwrap(),
        exact_plan::Plan::SERVING_ORIGIN
    );
    assert!(grant("/api/{id}", false).is_err());
    for url in [
        "//other/path",
        "/\\other/path",
        "https://example.com/path",
        "relative",
        "/x\ny",
        "/x ",
    ] {
        assert!(grant(url, true).is_err(), "{url:?}");
    }
}

#[test]
fn braces_open_and_close_expressions() {
    assert_eq!(expressions("a{b}c{d}"), Ok(vec!["b", "d"]));
    assert!(expressions("a{b").is_err());
    assert!(expressions("a}b").is_err());
    assert!(expressions("a{{b}}").is_err());
}

#[test]
fn a_pointer_is_rfc_6901s() {
    assert!(pointer_ok(""));
    assert!(pointer_ok("/data/items/0"));
    assert!(pointer_ok("/a~1b/~0c"));
    assert!(!pointer_ok("data.items"));
    assert!(!pointer_ok("/a~2"));
}

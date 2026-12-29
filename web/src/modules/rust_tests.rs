use super::check;

#[test]
fn seeded_modules_that_a_page_cannot_start_are_refused() {
    let refusal = |body: &str| check(&wat::parse_str(format!("(module {body})")).unwrap());
    assert_eq!(refusal("(memory 1 4096)"), Ok(()));
    for (body, expected) in [
        (
            r#"(import "env" "now" (func)) (memory 1 4096)"#,
            "imports env.now",
        ),
        ("(func $go) (memory 1 4096) (start $go)", "start function"),
        ("(memory 1)", "at most 256 MiB"),
        ("(memory 1 4097)", "at most 256 MiB"),
        ("(memory 1 4096 shared)", "one private 32-bit memory"),
        ("", "0 memories"),
    ] {
        let error = refusal(body).unwrap_err();
        assert!(error.contains(expected), "{body}: {error}");
    }
    assert!(check(b"\0asm").is_err());
}

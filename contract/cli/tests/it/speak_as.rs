//! Say how a screen reader reads a text (LLP 1172.015 E3).

const SPELLING: &str = r#"component App:
  state spelled = true
  view:
    column:
      text "cat" speak-as=(spelled ? "spell-out" : "normal")
      text:
        text "Let’s eat, "
        text "Grandma!" speak-as="literal-punctuation"
"#;

/// The web, iOS and macOS take `source`. Any other host names `line` and the remedy.
pub(super) fn check_hosts(source: &str, line: u32, remedy: &str) {
    let hosts = (&["web", "ios", "macos"][..], "iOS, macOS or web entry");
    check_hosts_of(hosts, source, line, remedy);
}

/// The hosts take `source`. Any other names `line`, the remedy and the entries that could use it.
pub(super) fn check_hosts_of(
    (hosts, entries): (&[&str], &str),
    source: &str,
    line: u32,
    remedy: &str,
) {
    let path = std::path::Path::new("app.contract");
    let (plan, map) = contract::compile_path_source_mapped(path, source).unwrap();
    let mut session = contract::CompileSession::new();
    session.set_contract_overlay(path, source);
    for &host in contract::MODULE_TARGETS {
        let built = contract::check_plan_target(&plan, host, Some(&map), path);
        let saved = contract::check_plan_target(&plan, host, None, path);
        let checked = session.check_target(path, Some(host), &mut Default::default());
        if hosts.contains(&host) {
            built.unwrap();
            saved.unwrap();
            checked.unwrap();
            continue;
        }
        let refusal = &checked.err().unwrap()[0];
        assert_eq!(refusal.span.line, line);
        assert!(refusal.message.contains(remedy), "{refusal}");
        assert!(refusal.message.contains(entries), "{refusal}");
        assert_eq!(saved.unwrap_err()[0].message, refusal.message);
        assert_eq!(built.unwrap_err()[0].message, refusal.message);
    }
}

#[test]
fn hosts_that_cannot_change_the_speech_refuse_the_attribute() {
    check_hosts(SPELLING, 5, "Remove `speak-as`");
}

#[test]
fn speak_as_takes_the_words_of_css_on_a_text() {
    for (from, to, says) in [
        (
            "\"literal-punctuation\"",
            "\"digits\"",
            "`speak-as` takes \"normal\"",
        ),
        (
            "text \"cat\" speak-as",
            "button \"cat\" speak-as",
            "not on `button`",
        ),
        (
            "speak-as=\"lit",
            "speechAlwaysIncludesPunctuation=\"lit",
            "speak-as",
        ),
    ] {
        let source = SPELLING.replacen(from, to, 1);
        assert_ne!(source, SPELLING, "{from}");
        let error = contract::compile(&source).unwrap_err().to_string();
        assert!(error.contains(says), "{to}: {error}");
    }
}

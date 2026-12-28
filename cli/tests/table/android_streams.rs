//! `exact check android` for a stream that `event_streams` declares (LLP 1016.000 D12).
use super::run;

#[test]
fn android_check_binds_a_declared_stream_to_the_signed_in_account() {
    const AUTH: &str = r#","auth":{"kind":"oauth2-pkce","issuer":"https://id.example","clientId":"android","authorizationEndpoint":"https://id.example/authorize","tokenEndpoint":"https://id.example/token","userInfoEndpoint":"https://id.example/me","resource":"https://example.org/books","scopes":["openid"],"callback":"com.example.reader:/oauth","secret":"auth.access_token"}"#;
    const BOUND: &str = r#"type Account = { subject: string, state: string }
source prices(reader: string, page: string) -> string:
  url "https://example.test/{reader}/prices"
  header "X-Page" "{page}"
component App:
  state log = ""
  state live = true
  resource account = exactAccount() as shape Account
  derive ready = account.state == "signed-in" && live
  resource event = prices(account.subject, "1") when account.state == "signed-in" as shape string else empty()
  action record:
    log = log + event
  view:
    text (ready ? log : "")
"#;
    let check = |contract: &str, more: &str| {
        let manifest = format!(
            r#"{{"app":{{"id":"dev.exact.feed","name":"Feed"}}{more},"event_streams":{{"event":{{"on_event":"record"}}}}}}"#
        );
        let files: [(&str, &[u8]); 2] = [
            ("app.contract", contract.as_bytes()),
            ("app.json", manifest.as_bytes()),
        ];
        let out = run("exact check android", &files).0;
        (out.exit_code, format!("{:?}", out.findings))
    };
    let plain = r#"source prices() -> string:
  url "https://example.test/prices"
component App:
  state log = ""
  resource event = prices() as shape string else empty()
  action record:
    log = log + event
  view:
    text log
"#;
    assert_eq!(check(plain, "").0, 0, "{}", check(plain, "").1);
    let gate = r#"when account.state == "signed-in" as"#;
    for bound in [
        gate,
        r#"when account.state == "signed-in" && live as"#,
        "when ready as",
        r#"when account.state == "signed-in" && live && log != "end" as"#,
        r#"when ready && (live || log == "") as"#,
    ] {
        let (code, findings) = check(&BOUND.replace(gate, bound), AUTH);
        assert_eq!(code, 0, "{bound}: {findings}");
    }
    let subject = "prices(account.subject, \"1\")";
    for (from, to) in [
        (gate, "as"),
        (gate, "when live as"),
        (
            gate,
            r#"when account.state == "signed-in" && ready || live as"#,
        ),
        (
            gate,
            r#"when (account.state == "signed-in" ? live : true) as"#,
        ),
        (gate, r#"when account.state == "signed-in" || live as"#),
        (gate, r#"when account.state == "signed-out" as"#),
        (subject, "prices(\"ann\", \"1\")"),
        (subject, "prices(account.state, \"1\")"),
    ] {
        assert_eq!(BOUND.matches(from).count(), 1, "{from}");
        let (code, findings) = check(&BOUND.replace(from, to), AUTH);
        assert_eq!(code, 1, "{to}: {findings}");
        let why = "bind the stream `event` to the signed-in account";
        assert!(findings.contains(why), "{to}: {findings}");
    }
    // The subject and the state of one account come from one resource that always reads it.
    let account = "  resource account = exactAccount() as shape Account\n";
    let second = "  resource other = exactAccount() as shape Account\n";
    let gated = "exactAccount() when live as shape Account else empty(subject=\"\", state=\"\")";
    let of_other = r#"when other.state == "signed-in" as"#;
    let both = BOUND.replace(account, &format!("{account}{second}"));
    assert_eq!(check(&both, AUTH).0, 0, "{}", check(&both, AUTH).1);
    for apart in [
        both.replace(gate, of_other),
        both.replace(subject, "prices(other.subject, \"1\")"),
        BOUND.replace("exactAccount() as shape Account", gated),
    ] {
        let (code, findings) = check(&apart, AUTH);
        assert_eq!(code, 1, "{apart}: {findings}");
        let why = "from one `exactAccount()` without `when`";
        assert!(findings.contains(why), "{findings}");
        // It points at the stream.
        let line = apart
            .lines()
            .position(|line| line.contains("resource event"));
        let place = format!("line: {}", line.unwrap() + 1);
        assert!(findings.contains(&place), "{place}: {findings}");
    }
}

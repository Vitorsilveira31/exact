//! What the `urls` and `reachability` claims say about pages behind a sign-in guard.

use exact_session_verify::{verify, Options};
use exact_session_verify_api::{Fact, Outcome};

const APP: &str = r#"routes nav:
  tab diary "/"
    when signedIn else redirect login
  tab shop "/shop"
    when signedIn else redirect login
    product "/products/:id"
  login "/login" ?next: string = "/"
    when !signedIn else redirect diary
  notfound
component App:
  state token = "" persist
  state loaded = false
  derive signedIn = token != ""
  derive next = searchParam(top(nav), "next")
  action enter:
    token = "a"
    loaded = true
    nav = reset(nav, next == "" ? "/" : next)
  action show:
    nav = open(nav, "/products/7")
  view:
    column navigationKey=`${top(nav).id}`:
      if signedIn:
        text top(nav).name
        if top(nav).name == "diary":
          button "Show" press=show testId="show"
      else:
        button "Enter" press=enter testId="enter"
"#;

/// The verdict of `urls`, and all that the claim says.
fn urls(source: &str) -> (&'static str, String) {
    claim(source, "", Fact::Urls)
}

/// The verdict of one fact, and all that its claim says.
fn claim(source: &str, tests: &str, fact: Fact) -> (&'static str, String) {
    let app = tempfile::tempdir().unwrap();
    let write = |name: &str, text: &str| std::fs::write(app.path().join(name), text).unwrap();
    write("app.json", r#"{"app":{"id":"test.guards","name":"Guards"}}"#);
    write("app.contract", source);
    write("app.test.contract", tests);
    let options = Options { depth: 2, ..Options::default() };
    let receipt = verify(app.path(), &options, exact_session::built_carrier(), None).unwrap();
    let claim = receipt.claim(fact);
    let verdict = match claim.outcome() {
        Outcome::Held { .. } => "held",
        Outcome::False { .. } => "false",
        Outcome::Unknown { .. } => "unknown",
        Outcome::NotProven { .. } => "not proven",
    };
    (verdict, claim.to_string())
}

fn changed(from: &str, to: &str) -> String {
    assert_eq!(APP.matches(from).count(), 1, "{from}");
    APP.replace(from, to)
}

#[test]
fn a_kept_sign_in_opens_the_pages_behind_it_again() {
    let (verdict, claim) = urls(APP);
    assert_eq!(verdict, "held", "{claim}");
    assert!(!claim.contains("Not shown to reopen"), "{claim}");
}

#[test]
fn a_declared_redirect_is_no_broken_address_and_is_named() {
    let (verdict, claim) = urls(&changed(" persist", ""));
    assert_eq!(verdict, "held", "{claim}");
    // An address that no route matches opens above the guarded page of its tab.
    assert!(claim.contains("lets a guard admit them: /, /no-declared-route/"), "{claim}");
    assert!(claim.contains(", /products/7"), "{claim}");
}

#[test]
fn a_page_behind_a_guard_that_reopens_elsewhere_is_false() {
    let source = changed("nav = open(nav, \"/products/7\")", "nav = push(nav, \"/products/7\")");
    let (verdict, claim) = urls(&source);
    assert_eq!(verdict, "false", "{claim}");
    let tabs = "from \"/products/7\" \"diary\"";
    assert!(claim.contains(tabs) && claim.contains("to \"/products/7\" \"shop\""), "{claim}");
}

#[test]
fn a_page_that_a_relaunch_leaves_blank_is_not_held() {
    let shown = "        text top(nav).name\n        if top(nav).name == \"diary\":";
    let source = changed(shown, "        if loaded && top(nav).name == \"diary\":");
    let (verdict, claim) = urls(&source);
    assert_eq!(verdict, "unknown", "{claim}");
    assert!(claim.contains("at /: a cold open draws nothing"), "{claim}");
}

/// The sign-in takes a typed code, which the walk never has.
const PASSES: &str = r#"
test "A code opens the diary":
  type "code" "kit"
  tap "enter"
  expect text "at" == "diary"
  tap "show"
test "A code opens the shop":
  open "/shop"
  type "code" "kit"
  tap "enter"
test "A code opens no page":
  open "/no/such/page/here"
  type "code" "kit"
  tap "enter"
"#;

fn coded() -> String {
    let button = "        button \"Enter\" press=enter testId=\"enter\"";
    let typed = "        input bind=code aria-label=\"Code\" testId=\"code\"\n        if code == \"kit\":\n  ";
    changed(button, &format!("{typed}{button}"))
        .replace("  state loaded", "  state code = \"\"\n  state loaded")
        .replace("text top(nav).name", "text top(nav).name testId=\"at\"")
}

#[test]
fn a_page_behind_a_sign_in_is_reached_by_the_test_that_signs_in() {
    let (verdict, said) = claim(&coded(), PASSES, Fact::Reachability);
    assert_eq!(verdict, "held", "{said}");
    assert!(said.contains("product by the test \"A code opens the diary\""), "{said}");
    assert!(said.contains("login by `open /`"), "{said}");
}

#[test]
fn a_page_behind_a_sign_in_that_no_passing_test_reaches_is_unknown_and_named() {
    let failing = PASSES.replace("== \"diary\"", "== \"shop\"");
    let partly = PASSES.replace("  open \"/shop\"\n", "");
    let all = "reaches: diary, shop, product, notfound";
    for (tests, left) in
        [("", all), (&failing, "reaches: diary, product"), (&partly, "reaches: shop")]
    {
        let (verdict, said) = claim(&coded(), tests, Fact::Reachability);
        assert_eq!(verdict, "unknown", "{said}");
        assert!(said.contains(left) && said.contains("app.test.contract"), "{said}");
    }
}

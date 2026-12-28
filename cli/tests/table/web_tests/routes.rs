//! The route that an address opens in a test.
use super::super::{run, Files};

#[test]
#[ignore = "real browser and routes that redirect"]
fn a_web_test_follows_the_redirect_of_its_opening_address() {
    let app = br#"routes nav:
  home "/":
    when open else redirect login
  account "/account":
    when open else redirect login
  login "/login"
  redirect "/old" -> login
component App:
  state open = false persist
  view:
    column:
      text top(nav).name testId="route"
"#;
    let suite = br#"test "guard at the root":
  expect text "route" == "login"
test "guard":
  at "/account"
  expect text "route" == "login"
test "redirect":
  at "/old"
  expect text "route" == "login"
  reload
  expect text "route" == "login"
test "no redirect":
  at "/account"
  stored open true
  expect text "route" == "account"
"#;
    // The server answers `/` with the redirect, before any page of the app.
    let served = br#"routes nav:
  home "/home"
  login "/login"
  redirect "/" -> home
  notfound render=build
component App:
  view:
    column:
      text top(nav).name testId="route"
"#;
    let at_root = br#"test "redirect at the root":
  expect text "route" == "home"
"#;
    for (app, suite) in [(&app[..], &suite[..]), (served, at_root)] {
        let files: Files = &[
            (
                "app.json",
                br#"{"app":{"id":"example.test","name":"Test"}}"#,
            ),
            ("app.contract", app),
            ("app.test.contract", suite),
        ];
        for command in ["exact test", "exact test web"] {
            let (out, _) = run(command, files);
            assert_eq!(out.exit_code, 0, "{command}: {:#?}", out.findings);
        }
    }
}

#[test]
fn the_earlier_of_two_routes_that_match_opens_without_a_browser() {
    opens_the_earlier_route("exact test");
}

#[test]
#[ignore = "launches a browser"]
fn the_earlier_of_two_routes_that_match_opens_in_a_browser() {
    opens_the_earlier_route("exact test web");
}

fn opens_the_earlier_route(command: &str) {
    let app = br#"routes nav:
  home "/"
    newNote "/notes/new"
    note "/notes/:id" ?tab: string = ""
      edit "/notes/:id/edit"
  order "/orders/:number: uint" ?page: uint = 1
  redirect "/old/:id" -> note
component App:
  action follow(url: string):
    nav = go(nav, url)
  action show(id: string):
    nav = push(nav, path("note", id))
  view:
    main navigationKey=top(nav).id.toString() navigate=follow:
      text top(nav).name testId="route"
      text depth(nav).toString() testId="depth"
      link "Compose" testId="compose" href="/notes/new"
      button "Seven" testId="seven" press=show("7")
      button "New" testId="new" press=show(top(nav).name == "home" ? "new" : "8")
"#;
    let suite = br#"test "literal":
  at "/notes/new"
  expect text "route" == "newNote"
  expect text "depth" == "2"
test "capture":
  at "/notes/7"
  expect text "route" == "note"
  expect text "depth" == "2"
test "Back skips the route that does not own its URL":
  at "/notes/new/edit"
  expect text "route" == "edit"
  expect text "depth" == "2"
test "a redirect to a URL that two routes match":
  at "/old/new"
  expect text "route" == "newNote"
test "link and named path":
  tap "compose"
  expect text "route" == "newNote"
  tap "seven"
  expect text "route" == "note"
test "a value that names the other route is refused":
  tap "new"
"#;
    let files: Files = &[
        (
            "app.json",
            br#"{"app":{"id":"example.test","name":"Test"}}"#,
        ),
        ("app.contract", app),
        ("app.test.contract", suite),
    ];
    let (out, _) = run(command, files);
    let lines: Vec<_> = (out.findings.iter())
        .map(|f| (f.id.as_str(), f.range.as_ref().unwrap().line))
        .collect();
    assert_eq!(lines, [("verify.false", 22)], "{:#?}", out.findings);
}

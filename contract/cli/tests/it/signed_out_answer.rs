//! `lower-signed-out-answer`: a resource that shows the next person what the last one loaded.

const APP: &str = r#"type Account = { token: string, name: string }
type Orders = { title: string }
source getOrders(token: string) -> Orders:
  url "https://notes.example/orders?of={token}"
source getMine() -> Orders:
  url "https://notes.example/mine"
  header "Authorization" "Bearer {secret:api.token}"
routes nav:
  tab home "/"
  login "/login"
component App:
  state token = "" persist
  state other = ""
  state saved = Account(token="", name="") persist
  state member: option<string> = none
  derive key = token
  derive header = `Bearer ${key}`
  derive person = saved
  resource orders = getOrders(token) as shape Orders
  action out:
    token = ""
    nav = reset(nav, "/login")
  action enter(to: string):
    token = to
    saved = Account(token=to, name=to)
    member = some(to)
    other = to
  view:
    column navigationKey=`${top(nav).id}`:
      text orders.title
      input value=other change=enter aria-label="Code"
      button "Out" press=out
"#;

fn warned(source: &str) -> Vec<String> {
    let (result, warnings) = contract::compile_warned(source);
    result.unwrap_or_else(|e| panic!("{e}\n{source}"));
    (warnings.into_iter())
        .filter(|w| w.id == "lower-signed-out-answer")
        .map(|w| w.message)
        .collect()
}

/// The warnings of [`APP`] with each `(from, to)` replaced.
fn with(edits: &[(&str, &str)]) -> Vec<String> {
    warned(&edits.iter().fold(APP.to_owned(), |app, (from, to)| {
        assert!(app.contains(from), "{from}");
        app.replace(from, to)
    }))
}

const ASKS: &str = "getOrders(token)";
const CLEARS: &str = "    token = \"\"\n";

#[test]
fn an_answer_that_outlives_a_sign_out_is_named_with_the_condition_to_add() {
    let said = "after a sign-out the next person sees what `orders` loaded for the one who left, until a new answer arrives, or for good if that request fails. The request reads `token`, which `out` clears. Add `when token != \"\"`, which removes the answer as soon as it is false";
    assert_eq!(with(&[]), [said]);
    for asks in ["getOrders(key)", "getOrders(header)"] {
        assert_eq!(with(&[(ASKS, asks)]), [said], "{asks}");
    }
    let orders = "  resource orders = getOrders(token) as shape Orders\n";
    let two = format!("{orders}{}", orders.replace("orders =", "past ="));
    let both = said.replace("`orders`", "`orders`, `past`");
    assert_eq!(with(&[(orders, &two)]), [both.as_str()]);
    // The sign-out also clears a search that one of them is asked with.
    let search = two.replacen("getOrders(token)", "getOrders(`${other}${token}`)", 1);
    let clears = format!("    other = \"\"\n{CLEARS}");
    assert_eq!(with(&[(orders, &search), (CLEARS, &clears)]), [both]);
}

#[test]
fn the_condition_that_the_warning_names_ends_it() {
    let record = "    saved = Account(token=\"\", name=\"\")\n";
    let update = "    saved = saved with { token: \"\" }\n";
    let none = "    member = none\n";
    for (clears, asks, when) in [
        (CLEARS, ASKS, "token != \"\""),
        (record, "getOrders(saved.token)", "saved.token != \"\""),
        (update, "getOrders(saved.token)", "saved.token != \"\""),
        (update, "getOrders(person.token)", "saved.token != \"\""),
        (none, "getOrders(member ?? \"\")", "member != none"),
    ] {
        let said = with(&[(CLEARS, clears), (ASKS, asks)]);
        assert_eq!(said.len(), 1, "{clears}{asks}");
        assert!(
            said[0].contains(&format!("Add `when {when}`")),
            "{}",
            said[0]
        );
        let gated = format!("{asks} when {when}");
        assert!(
            with(&[(CLEARS, clears), (ASKS, &gated)]).is_empty(),
            "{gated}"
        );
    }
}

#[test]
fn a_request_without_the_person_or_a_sign_out_is_quiet() {
    let leaves = "    nav = reset(nav, \"/login\")\n";
    for (from, to) in [
        // The action that calls `reset` clears nothing, or the action that clears does not call it.
        (CLEARS, ""),
        (leaves, ""),
        (leaves, "    nav = go(nav, \"/login\")\n"),
        (CLEARS, "    token = \"guest\"\n"),
        (ASKS, "getOrders(\"public\")"),
        (ASKS, "getOrders(other)"),
        // A function of the app answers at once.
        (ASKS, "sorted(token)"),
        // Only the name in the record is cleared.
        (
            CLEARS,
            "    token = \"guest\"\n    saved = saved with { name: \"\" }\n",
        ),
    ] {
        assert!(with(&[(from, to)]).is_empty(), "{from}{to}");
    }
    let name = "    saved = saved with { name: \"\" }\n";
    assert!(with(&[(CLEARS, name), (ASKS, "getOrders(saved.token)")]).is_empty());
}

#[test]
fn a_list_and_a_page_sequence_start_again_and_are_quiet() {
    let each = "each = getOrders(token) for other in [\"a\"] as shape Orders";
    let pages = "pages = getPages(token, cursor ?? \"\")\n    pages cursor: string\n    next page => page.next\n    limit 3";
    for asks in [each, pages] {
        let source = "source getPages(token: string, after: string) -> Page:\n  url \"https://notes.example/orders?of={token}&after={after}\"\ntype Page = { items: Orders[2], next: string? }\n";
        let app = APP.replace("orders = getOrders(token) as shape Orders", asks);
        let app = app.replace("text orders.title", "text \"\"");
        assert!(warned(&format!("{source}{app}")).is_empty(), "{asks}");
    }
}

#[test]
fn a_request_with_a_secret_is_asked_for_a_person() {
    let said = with(&[(ASKS, "getMine()")]);
    assert_eq!(said.len(), 1);
    let why = "The request sends the secret `api.token`. Add a `when` that is false while nobody is signed in";
    assert!(said[0].contains(why), "{}", said[0]);
    let leaves = "    nav = reset(nav, \"/login\")\n";
    assert!(with(&[(ASKS, "getMine()"), (leaves, "")]).is_empty());
    assert!(with(&[(ASKS, "getMine() when token != \"\"")]).is_empty());
}

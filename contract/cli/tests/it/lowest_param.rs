//! `lower-lowest-param`: the first value of `params` where two routes share the name.

fn warned(routes: &str, read: &str) -> Vec<String> {
    let source = format!(
        "routes nav:\n{routes}component App:\n  derive id = {read}\n  view:\n    column navigationKey=`${{top(nav).id}}`:\n      text id\n"
    );
    let (result, warnings) = contract::compile_warned(&source);
    result.unwrap_or_else(|e| panic!("{e}\n{source}"));
    (warnings.into_iter())
        .filter(|w| w.id == "lower-lowest-param")
        .map(|w| w.message)
        .collect()
}

const TWO: &str = "  home \"/\"\n    topic \"/topic/:id\"\n    phrase \"/phrase/:id\"\n";
const FIRST: &str = "params(nav, \"id\").at(0) ?? \"\"";

#[test]
fn the_lowest_value_of_a_shared_name_is_named_with_the_current_one() {
    let said = "this is the `id` of the lowest screen that has one, not of the current screen. The routes `topic` and `phrase` both have the parameter `id`, so with one open over the other this is the lower one's. For the current screen, read `top(nav).params.id`. If you want the lower one's, give the two parameters different names";
    assert_eq!(warned(TWO, FIRST), [said]);
    assert_eq!(warned(TWO, "first(params(nav, \"id\")) ?? \"\""), [said]);
}

#[test]
fn a_read_that_cannot_take_another_routes_value_is_quiet() {
    let continued = "  home \"/\"\n    item \"/item/:id\"\n      edit \"/item/:id/edit\"\n";
    let own = "  home \"/\"\n    topic \"/topic/:id\"\n    phrase \"/phrase/:word\"\n";
    for (routes, read) in [
        (continued, FIRST),
        (own, FIRST),
        (TWO, "top(nav).params.id"),
        (TWO, "params(nav, \"id\").at(-1) ?? \"\""),
        (TWO, "params(nav, \"id\").join(\", \")"),
    ] {
        assert!(warned(routes, read).is_empty(), "{routes}{read}");
    }
}

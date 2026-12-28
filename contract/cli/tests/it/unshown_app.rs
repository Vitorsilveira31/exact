//! `lower-unshown-app`: the first component in the file is the root, and the app the author
//! meant stands below it.

use super::warnings::warned;

const ID: &str = "lower-unshown-app";
const MASTHEAD: &str = "component Masthead:\n  view:\n    text \"The Village Post\"\n";
const TODAY: &str = "  view:\n    column:\n      Masthead()\n      text \"Today\"\n";

#[test]
fn an_app_below_the_root_is_named_with_its_move() {
    let src = format!("{MASTHEAD}component App:\n{TODAY}");
    assert_eq!(warned(&src), [(ID.to_string(), 4)]);
    let (_, warnings) = contract::compile_warned(&src);
    assert_eq!(
        warnings[0].message,
        "nothing shows `App`: the app opens the first component in the file, which is `Masthead`. Move `App` above `Masthead`"
    );
    // An `App` that leaves the root out, and one that a third component draws.
    let apart = format!("{MASTHEAD}component App:\n  view:\n    text \"Today\"\n");
    assert_eq!(warned(&apart), [(ID.to_string(), 4)]);
    let framed = format!("{src}component Frame:\n  view:\n    App()\n");
    assert_eq!(warned(&framed), [(ID.to_string(), 4)]);
}

/// Another name is the app's when nothing draws it and it draws the root, itself or through
/// the parts between them.
#[test]
fn the_component_that_draws_the_root_is_named_by_any_name() {
    let src = format!("{MASTHEAD}component Newspaper:\n{TODAY}");
    assert_eq!(warned(&src), [(ID.to_string(), 4)]);
    let through =
        format!("{MASTHEAD}component Page:\n{TODAY}component Newspaper:\n  view:\n    Page()\n");
    assert_eq!(warned(&through), [(ID.to_string(), 9)]);
}

#[test]
fn an_app_that_shows_and_a_spare_part_are_quiet() {
    let first = format!("component App:\n{TODAY}{MASTHEAD}");
    let spare = "component Spare:\n  view:\n    text \"later\"\n";
    let drawn =
        "component Shell:\n  view:\n    App()\ncomponent App:\n  view:\n    text \"Today\"\n";
    let routed = "routes nav:\n  home \"/\" App\n  notfound render=build\ncomponent Shell:\n  view:\n    main navigationKey=`${top(nav).id}`:\n      outlet\ncomponent App:\n  view:\n    text \"Today\"\n";
    for src in [
        first.clone(),
        format!("{first}{spare}"),
        // `App` is the root, so what draws it is a spare part too.
        format!("{first}component Frame:\n  view:\n    App()\n"),
        format!("{MASTHEAD}{spare}"),
        drawn.to_string(),
        routed.to_string(),
    ] {
        assert_eq!(warned(&src), [], "{src}");
    }
}

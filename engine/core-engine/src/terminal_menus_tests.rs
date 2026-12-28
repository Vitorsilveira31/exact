use super::*;

#[test]
fn a_menu_that_only_turns_is_the_menu_already_shown() {
    let at = |node| Occurrence {
        node,
        generation: 1,
        visit: None,
        surface: None,
    };
    let menu = |root, rtl| Binding {
        opener: at(1),
        root: at(root),
        area: Default::default(),
        rtl,
        hide: false,
        anchor: None,
        name: "menu".into(),
        site: 1,
        parent: None,
        label: Default::default(),
    };
    let mut shown = [menu(2, false)];
    assert!(turn(&mut shown, &[menu(2, true)]));
    assert!(shown == [menu(2, true)]);
    assert!(!turn(&mut shown, &[menu(2, true)]));
    turn(&mut shown, &[menu(3, true)]);
    assert!(shown != [menu(3, true)]);
}

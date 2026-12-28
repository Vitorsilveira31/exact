#[test]
#[ignore = "opens and closes notes in an AppKit window with direct and worker sessions"]
fn a_disclosure_opens_speaks_and_returns_the_focus() {
    for worker in [false, true] {
        super::exercise_list_fixture(
            worker,
            "Disclosure",
            include_str!("disclosure.contract"),
            include_str!("DisclosureWindow.swift"),
        );
    }
}

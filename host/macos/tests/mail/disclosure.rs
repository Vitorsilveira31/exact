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

#[test]
#[ignore = "toggles two grouped sections beside a deck and in a folded split"]
fn sidebar_disclosure_preserves_the_visit() {
    super::exercise_list_fixture(
        true,
        "SidebarDisclosure",
        include_str!("../../../../apps/apple-list/disclosure.contract"),
        include_str!("SidebarDisclosureWindow.swift"),
    );
}

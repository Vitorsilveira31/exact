use super::exercise_list_fixture;

#[test]
#[ignore = "moves the pointer over drawings, pictures and text in an offscreen AppKit window"]
fn pointer_over_leaves_on_appkit() {
    exercise_list_fixture(
        false,
        "Leaves",
        include_str!("leaves.contract"),
        include_str!("LeavesWindow.swift"),
    );
}

#[test]
#[ignore = "sends AppKit mouse and key events through an offscreen window"]
fn event_facts_in_a_window() {
    exercise_list_fixture(
        false,
        "EventFacts",
        include_str!("events.contract"),
        include_str!("EventFacts.swift"),
    );
}

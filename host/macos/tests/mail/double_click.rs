use super::exercise_list_fixture;

fn exercise(worker: bool) {
    exercise_list_fixture(
        worker,
        "DoubleClick",
        include_str!("double-click.contract"),
        include_str!("DoubleClickWindow.swift"),
    );
}

#[test]
#[ignore = "double-clicks each kind of element in a worker AppKit window"]
fn double_clicks_on_appkit() {
    exercise(true);
}

#[test]
#[ignore = "double-clicks each kind of element in a direct AppKit window"]
fn double_clicks_on_main() {
    exercise(false);
}

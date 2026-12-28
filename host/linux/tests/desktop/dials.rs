use super::*;

#[path = "../support/dial.rs"]
mod dial;

/// A drag of a slider paints the window at each value that it reaches.
#[test]
fn a_dragged_slider_moves_the_colours_that_follow_its_dial() {
    use exact_core_engine::forms::ControlEdit::{Adjust, Commit};
    let fill = |frame: &Frame| match &frame.background {
        Some(Background::Fills(fills)) => Some(fills[0].rgba),
        _ => None,
    };
    let open = |plan| -> Host { Host::boot(plan, "/", (), (), (320, 100)).unwrap() };
    let host = open(dial::app());
    let slider = target(&host, "hue");
    let drag = |value| {
        let commit = false;
        Action::Control(slider, Adjust { value, commit })
    };
    let frames = replies(
        host,
        [
            Action::Presented(1),
            drag(120.),
            Action::Presented(2),
            drag(7.),
            Action::Presented(3),
            Action::Control(slider, Commit(7.)),
            Action::End,
        ],
    );
    let expected = [295, 120, 7].map(|hue| {
        let still = replies(open(dial::fixed(hue)), [Action::Presented(1), Action::End]);
        fill(&still[0])
    });
    assert!(expected[0].is_some() && expected[0] != expected[1]);
    assert_eq!(frames.iter().map(fill).collect::<Vec<_>>(), expected);
}

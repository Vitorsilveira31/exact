//! Keyframes of a background beside presses and a changing stacking order.
use super::{compile_plan, wire};
use exact_android::{FixedMeasure, Session};
use exact_engine_api::{SafeAreaInsets, Viewport};

/// Play a background on whichever of two overlapping boxes is on top, and press where they overlap.
/// `animations` holds what the red and the blue box play while red is on top, then while blue is.
/// The error names the first step that has the press, the order or the keyframes on the wrong box.
fn overlap(animations: [[&str; 2]; 2], dark: bool) -> Result<(), String> {
    let [[red, red_below], [blue_below, blue]] = animations;
    let plan = compile_plan(&format!(
        r##"keyframes flash:
  from background-color="light-dark(#ff0000, #800000)"
  to background-color="light-dark(#0000ff, #000080)"
component App:
  state redOnTop = true
  state pressed = "none"
  action pressRed:
    pressed = "red"
    redOnTop = false
  action pressBlue:
    pressed = "blue"
    redOnTop = true
  view:
    view position="relative" width=240 height=160:
      button testId="red" aria-label="Red" press=pressRed position="absolute" top=0 left=0 width=160 height=100 background-color="#808080" z-index=(redOnTop ? 2 : 1) animation=(redOnTop ? "{red}" : "{red_below}")
      button testId="blue" aria-label="Blue" press=pressBlue position="absolute" top=40 left=60 width=160 height=100 background-color="#808080" z-index=(redOnTop ? 1 : 2) animation=(redOnTop ? "{blue_below}" : "{blue}")
      text pressed testId="pressed"
"##
    ));
    let viewport = Viewport {
        width: 390.,
        height: 844.,
        font: 16.,
    };
    let mut session =
        Session::boot(&plan, 1, viewport, SafeAreaInsets::default(), FixedMeasure).unwrap();
    session.set_dark(dark);
    let mut scene = wire::Mirror::default();
    let colours = if dark {
        [0x8000_00FF, 0x0000_80FF]
    } else {
        [0xFF00_00FF, 0x0000_FFFF]
    };
    let mut pressed = "none";
    for (step, [top, below]) in (1..).zip([["red", "blue"], ["blue", "red"], ["red", "blue"]]) {
        let update = scene.apply(&session.take_and_acknowledge_delta().unwrap());
        let label = scene.by_test_id("pressed").unwrap();
        if scene.nodes[&label].text != pressed {
            return Err(format!(
                "step {step}: the press went to {}",
                scene.nodes[&label].text
            ));
        }
        let [upper, lower] = [top, below].map(|name| scene.by_test_id(name).unwrap());
        let boxes = (scene.painted().into_iter()).filter(|id| [upper, lower].contains(id));
        if boxes.collect::<Vec<_>>() != [lower, upper] {
            return Err(format!("step {step}: {top} is not on top"));
        }
        if scene.nodes[&lower].keyframes.is_some() {
            return Err(format!("step {step}: {below} plays under {top}"));
        }
        let Some(wire) = &scene.nodes[&upper].keyframes else {
            return Err(format!("step {step}: {top} does not play"));
        };
        let motion = exact_scene::motion::decode_base64_wire(wire).unwrap();
        let played = motion.enter[0].stops.iter().map(|stop| stop.background);
        assert!(
            played.eq(colours.map(|rgba| Some([rgba; 2]))),
            "step {step}: the colours of {top}"
        );
        assert!(session.press(update.revision, upper, scene.nodes[&upper].generation, step));
        pressed = top;
    }
    // A change of the scheme reaches keyframes that already play.
    session.set_dark(!dark);
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    let mut played = scene
        .nodes
        .values()
        .filter_map(|node| node.keyframes.as_ref());
    let wire = played.next().unwrap();
    let motion = exact_scene::motion::decode_base64_wire(wire).unwrap();
    let from = if dark { 0xFF00_00FF } else { 0x8000_00FF };
    assert_eq!(motion.enter[0].stops[0].background, Some([from; 2]));
    Ok(())
}

#[test]
fn keyframes_and_presses_follow_the_box_on_top() {
    const PLAY: &str = "flash 1s linear both";
    for dark in [false, true] {
        overlap([[PLAY, "none"], ["none", PLAY]], dark).unwrap();
        let swapped = overlap([["none", PLAY], [PLAY, "none"]], dark);
        assert_eq!(swapped.unwrap_err(), "step 1: blue plays under red");
    }
}

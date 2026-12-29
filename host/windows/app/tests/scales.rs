//! Boxes that `scale` draws away from their layout, without motion (LLP 1271.005 D5).
#![cfg(feature = "standard")]
mod support;
use exact_windows::{Button, Held, Input::*};
use exact_windows_app::Standard;
use support::{click, open, pixel, send};

type Display = exact_windows::Display<Standard>;

const RED: u32 = 0xff0000;
const NONE: Held = Held {
    control: false,
    alt: false,
    shift: false,
    meta: false,
};

/// The rectangle that holds every red pixel: left, top, right and bottom.
fn red(display: &Display) -> Option<[i32; 4]> {
    let mut found: Option<[i32; 4]> = None;
    for (x, y) in
        (0..support::SIZE.1 as i32).flat_map(|y| (0..support::SIZE.0 as i32).map(move |x| (x, y)))
    {
        if pixel(display, x, y) == RED {
            let [l, t, r, b] = found.unwrap_or([x, y, x + 1, y + 1]);
            found = Some([l.min(x), t.min(y), r.max(x + 1), b.max(y + 1)]);
        }
    }
    found
}

fn press(display: &mut Display, x: i32, y: i32) {
    send(display, MouseDown(x, y, NONE));
    send(display, MouseUp(x, y, NONE));
}

/// A box from (100, 50) to (140, 70), and a page that logs what it hears.
fn page(scale: &str) -> String {
    format!(
        r##"component App:
  state log = ""
  state n = 2
  action clear:
    log = ""
  action down(e: PointerEvent):
    log = `${{log}}down ${{e.offsetX}},${{e.offsetY}} at ${{e.clientX}},${{e.clientY}} `
  action go(e: MouseEvent):
    log = `${{log}}press ${{e.offsetX}},${{e.offsetY}} `
  action over(on: bool):
    log = `${{log}}${{on ? "in" : "out"}} `
  action set(value: number):
    n = value
  view:
    column width=400 height=400:
      button testId="box" aria-label="Box" press=go pointerdown=down hover=over position="absolute" left=100 top=50 width=40 height=20 background-color="#ff0000" scale={scale}
      text log testId="log" position="absolute" top=200 left=0
      button press=clear testId="clear" position="absolute" top=300 left=0 width=40 height=20:
        text "x"
      for value in [0, 1, 2] key=value:
        button press=set(value) testId=`set-${{value}}` position="absolute" top=340 left=(value * 50) width=40 height=20:
          text "n"
"##
    )
}

fn heard(display: &mut Display) -> String {
    let log = display.host.text("log").unwrap_or_default();
    click(display, "clear");
    log.trim_end().to_owned()
}

#[test]
fn a_box_grows_on_one_axis_and_takes_the_pointer_where_it_shows() {
    let mut display = open(&page("\"2 1\""));
    assert_eq!(red(&display), Some([80, 50, 160, 70]));
    // The half that the scale added. The offset is in the box's own units.
    press(&mut display, 84, 60);
    assert_eq!(heard(&mut display), "down 2,10 at 84,60 in press 2,10");
    // The height is that of the layout.
    press(&mut display, 84, 48);
    press(&mut display, 84, 72);
    assert_eq!(heard(&mut display), "");
    send(&mut display, MouseMove(70, 60, NONE, Button::Up));
    send(&mut display, MouseMove(158, 60, NONE, Button::Up));
    send(&mut display, MouseMove(162, 60, NONE, Button::Up));
    assert_eq!(heard(&mut display), "in out");
}

#[test]
fn a_scale_that_follows_state_moves_the_pixels_and_the_targets() {
    let mut display = open(&page("`${n} 1`"));
    let watch = display.targets().watch();
    for (n, shown) in [
        (1, Some([100, 50, 140, 70])),
        (2, Some([80, 50, 160, 70])),
        (0, None),
        (2, Some([80, 50, 160, 70])),
    ] {
        click(&mut display, &format!("set-{n}"));
        assert_eq!(red(&display), shown, "scale {n}");
        let tree = watch.tree();
        let bounds = tree
            .items
            .iter()
            .find(|e| e.name == "Box")
            .map(|e| e.bounds);
        let visible = bounds
            .filter(|r| !r.is_empty())
            .map(|r| [r.x, r.y, r.x + r.w, r.y + r.h]);
        assert_eq!(visible, shown, "reader at scale {n}");
        press(&mut display, 84, 60);
        assert_eq!(heard(&mut display).is_empty(), n != 2, "scale {n}");
        press(&mut display, 120, 60);
        assert_eq!(heard(&mut display).is_empty(), n == 0, "scale {n}");
    }
}

#[test]
fn scales_multiply_and_keep_the_offsets_of_the_inner_box() {
    let mut display = open(
        r##"component App:
  state log = ""
  action down(e: PointerEvent):
    log = `${e.offsetX},${e.offsetY}`
  view:
    column width=400 height=400:
      column testId="a" position="absolute" left=100 top=100 width=40 height=40 scale="2 1":
        column testId="b" pointerdown=down position="absolute" left=0 top=10 width=20 height=20 background-color="#ff0000" scale="1 2"
      text log testId="log" position="absolute" top=300 left=0
"##,
    );
    assert_eq!(red(&display), Some([80, 100, 120, 140]));
    press(&mut display, 90, 110);
    assert_eq!(display.host.text("log").unwrap(), "5,5");
}

#[test]
fn a_label_in_a_scaled_box_still_sets_its_checkbox() {
    let mut display = open(
        r##"component App:
  state on = false
  action flip(value: bool):
    on = value
  view:
    column width=400 height=400:
      label position="absolute" left=100 top=100 width=100 height=30 scale="3 1":
        input type="checkbox" checked=on change=flip width=16 height=16
        text "Ready"
      text `${on}` testId="on" position="absolute" top=300 left=0
"##,
    );
    press(&mut display, 290, 126);
    assert_eq!(display.host.text("on").unwrap(), "true");
}

#[test]
fn a_scaled_box_covers_the_editor_of_a_field_where_it_shows() {
    let page = |scale| {
        format!(
            r##"component App:
  view:
    column width=400 height=400:
      input testId="field" aria-label="Name" position="absolute" left=0 top=50 width=90 height=20
      column position="absolute" left=100 top=50 width=40 height=20 background-color="#ff0000" scale={scale}
"##
        )
    };
    let above = |scale| {
        let mut display = open(&page(scale));
        let field = display.host.find("field").unwrap();
        display.host.set_focus(Some(field));
        send(&mut display, Tick);
        let shown = display.host.presented().unwrap();
        let above = &shown.covers.as_ref().unwrap().above;
        above
            .iter()
            .map(|r| [r.x, r.y, r.w, r.h])
            .collect::<Vec<_>>()
    };
    assert_eq!(above("1"), [[0; 4]; 0]);
    // The blend at the edge of the box can reach one pixel further.
    assert_eq!(above("\"2 1\""), [[79, 50, 11, 20]]);
}

#[test]
fn a_transition_of_none_changes_the_box_at_once() {
    let mut display = open(
        r##"component App:
  state on = false
  action turn:
    on = !on
  view:
    column width=400 height=400:
      column transition="none" position="absolute" left=100 top=50 width=40 height=20 background-color=(on ? "#ff0000" : "#0000ff") scale=(on ? 2 : 1)
      button press=turn testId="turn" position="absolute" top=300 left=0 width=40 height=20:
        text "x"
"##,
    );
    assert_eq!(red(&display), None);
    click(&mut display, "turn");
    assert_eq!(red(&display), Some([80, 40, 160, 80]));
}

#[test]
fn a_drawing_fills_its_scaled_box() {
    for (scale, left, right) in [(1.25, 105, 145), (1.5, 102, 150), (2., 96, 160)] {
        let display = open(&format!(
            r##"component App:
  view:
    column width=400 height=400:
      svg viewBox="0 0 40 20" position="absolute" left=100 top=50 width=40 height=20 scale="{scale} 1":
        rect x=8 width=32 height=20 fill="#ff0000"
"##,
        ));
        assert_eq!(red(&display), Some([left, 50, right, 70]), "scale {scale}");
    }
}

#[test]
fn a_picture_fills_its_scaled_box() {
    let page = |scale| {
        let display = open(&format!(
            r##"component App:
  view:
    column width=400 height=400:
      image "assets/sample.png" alt="Sample" position="absolute" left=100 top=50 width=40 height=20 object-fit="fill" scale={scale}
"##
        ));
        let painted = |x: i32| pixel(&display, x, 60) != 0xffffff;
        let shown = || (0..400).filter(|&x| painted(x));
        (shown().min().unwrap(), shown().max().unwrap())
    };
    assert_eq!(page("1"), (100, 139));
    assert_eq!(page("\"2 1\""), (80, 159));
}

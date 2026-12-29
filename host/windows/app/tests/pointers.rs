//! `pointerdown`, `pointermove` and `pointerup` without a window (LLP 1271.005 D12).
#![cfg(feature = "standard")]
mod support;
use exact_windows::{Button, Held, Input, Input::*};
use exact_windows_app::Standard;

type Display = exact_windows::Display<Standard>;

const NONE: Held = Held {
    control: false,
    alt: false,
    shift: false,
    meta: false,
};

fn open_at(source: &str, dpi: u32) -> Display {
    let mut display = support::open(source);
    send(
        &mut display,
        [Resize((200 * dpi / 96, 200 * dpi / 96), dpi), Expose],
    );
    display
}

fn open(source: &str) -> Display {
    open_at(source, 96)
}

fn send<const N: usize>(display: &mut Display, inputs: [Input; N]) {
    for input in inputs {
        support::send(display, input);
    }
}

/// A move with the button down, after more than four layout units.
fn drag(x: i32, y: i32, held: Held) -> Input {
    MouseMove(x, y, held, Button::Dragged)
}

/// What the page heard since the last call.
fn heard(display: &mut Display) -> String {
    let log = display.host.text("log").unwrap_or_default();
    let node = display.host.find("clear").unwrap();
    display.host.set_focus(Some(node));
    send(display, [Stroke("Enter", NONE, false)]);
    assert_eq!(display.host.text("log").unwrap_or_default(), "");
    log.trim_end().to_owned()
}

fn page(body: &str) -> String {
    format!(
        r##"component App:
  state log = ""
  state wide = 100
  action clear:
    log = ""
  action down(e: PointerEvent):
    log = `${{log}}down ${{e.offsetX}},${{e.offsetY}} `
  action move(e: PointerEvent):
    log = `${{log}}move ${{e.offsetX}},${{e.offsetY}} `
  action up(e: PointerEvent):
    log = `${{log}}up ${{e.offsetX}},${{e.offsetY}} `
  action lost(e: PointerEvent):
    log = `${{log}}lost ${{e.offsetX}},${{e.offsetY}} `
  action whole(e: PointerEvent):
    log = `${{log}}${{e.clientX}},${{e.clientY}} ${{e.button}} ${{e.buttons}} ${{e.pressure}} ${{e.pointerType}} ${{e.shiftKey}} ${{e.ctrlKey}} ${{e.altKey}} `
  action inner(e: PointerEvent):
    log = `${{log}}inner `
  action go:
    log = `${{log}}press `
  action slide(e: PointerEvent):
    log = `${{log}}slide `
    wide = 60
  view:
    column align-items="start" width=200 height=200:
{body}
      text log testId="log" position="absolute" top=140 left=0
      button press=clear testId="clear" position="absolute" top=180 left=0 width=40 height=20:
        text "x"
"##
    )
}

/// A button from (20, 10) to (120, 50).
fn handle() -> String {
    page(
        r#"      button press=go pointerdown=down pointermove=move pointerup=up margin-left=20 margin-top=10 width=100 height=40:
        text "Drag""#,
    )
}

#[test]
fn seeded_a_drag_keeps_its_element_and_ends_without_a_press() {
    let mut display = open(&handle());
    send(&mut display, [MouseDown(30, 20, NONE)]);
    send(&mut display, [drag(60, 25, NONE)]);
    // Outside the element, and outside the window.
    send(&mut display, [drag(190, 120, NONE)]);
    send(&mut display, [drag(-20, 400, NONE)]);
    send(&mut display, [MouseUp(-20, 400, NONE)]);
    assert_eq!(
        heard(&mut display),
        "down 10,10 move 40,15 move 170,110 move -40,390 up -40,390"
    );
    // The release is the end. Nothing hears moves outside the element any more.
    send(&mut display, [MouseMove(190, 120, NONE, Button::Up)]);
    assert_eq!(heard(&mut display), "");
}

#[test]
fn seeded_offsets_are_layout_units_at_any_scale() {
    let mut display = open_at(&handle(), 192);
    send(
        &mut display,
        [
            MouseDown(60, 40, NONE),
            drag(120, 50, NONE),
            MouseUp(121, 50, NONE),
        ],
    );
    assert_eq!(heard(&mut display), "down 10,10 move 40,15 up 40.5,15");
}

#[test]
fn seeded_a_click_ends_before_its_press() {
    let mut display = open(&handle());
    // A hand that shakes by up to four units still clicks.
    send(
        &mut display,
        [
            MouseDown(30, 20, NONE),
            MouseMove(33, 20, NONE, Button::Down),
            MouseUp(33, 20, NONE),
        ],
    );
    assert_eq!(heard(&mut display), "down 10,10 move 13,10 up 13,10 press");
    // A drag that returns to where it began is still a drag.
    send(
        &mut display,
        [
            MouseDown(30, 20, NONE),
            drag(60, 20, NONE),
            MouseUp(30, 20, NONE),
        ],
    );
    assert_eq!(heard(&mut display), "down 10,10 move 40,10 up 10,10");
    // Also when one message stands for both of its moves.
    send(
        &mut display,
        [
            MouseDown(30, 20, NONE),
            drag(30, 20, NONE),
            MouseUp(30, 20, NONE),
        ],
    );
    assert_eq!(heard(&mut display), "down 10,10 up 10,10");
}

#[test]
fn seeded_without_pointermove_a_long_way_still_presses() {
    let source = handle().replace(" pointermove=move", "");
    let mut display = open(&source);
    send(
        &mut display,
        [
            MouseDown(30, 20, NONE),
            drag(90, 20, NONE),
            MouseUp(90, 20, NONE),
        ],
    );
    assert_eq!(heard(&mut display), "down 10,10 up 70,10 press");
    // It hears the end outside the window too, but none of the moves.
    send(
        &mut display,
        [
            MouseDown(30, 20, NONE),
            drag(-20, 400, NONE),
            MouseUp(-20, 400, NONE),
        ],
    );
    assert_eq!(heard(&mut display), "down 10,10 up -40,390");
}

#[test]
fn seeded_a_lost_pointer_ends_the_press_once() {
    let told = handle().replace("pointerup=up", "pointerup=up pointercancel=lost");
    for (source, end) in [(handle(), "up"), (told, "lost")] {
        let mut display = open(&source);
        send(
            &mut display,
            [
                MouseDown(30, 20, NONE),
                drag(60, 25, NONE),
                Cancel,
                Cancel,
                MouseUp(60, 25, NONE),
            ],
        );
        let log = format!("down 10,10 move 40,15 {end} 40,15");
        assert_eq!(heard(&mut display), log);
    }
}

/// These places are 3.54 layout pixels apart, and 4.24 after rounding.
#[cfg(windows)]
#[test]
fn seeded_a_short_move_still_clicks_when_places_are_rounded() {
    let mut display = support::painted(&handle(), 192);
    send(
        &mut display,
        [
            MouseDown(61, 41, NONE),
            MouseMove(66, 46, NONE, Button::Down),
            MouseUp(66, 46, NONE),
        ],
    );
    assert_eq!(heard(&mut display), "down 10,10 move 13,13 up 13,13 press");
}

#[test]
fn seeded_a_release_that_the_page_moved_under_still_ends_the_press() {
    let mut display = open(&handle());
    send(&mut display, [MouseDown(30, 20, NONE)]);
    let release = display.targets().capture(MouseUp(31, 20, NONE));
    let press = display.targets().capture(MouseDown(31, 20, NONE));
    send(&mut display, [Resize((300, 300), 96), Expose]);
    assert!(display.deliver(release, |frame, _| Ok(frame)).unwrap());
    assert_eq!(heard(&mut display), "down 10,10 up 11,10");
    assert!(display.deliver(press, |frame, _| Ok(frame)).unwrap());
    assert_eq!(heard(&mut display), "");
}

#[test]
fn seeded_the_innermost_element_that_listens_hears_the_pointer() {
    let mut display = open(&page(
        r#"      box pointerdown=down pointermove=move pointerup=up width=200 height=100:
        column align-items="start":
          button press=go margin-left=10 margin-top=10 width=60 height=30 testId="plain":
            text "Plain"
          box pointerdown=inner margin-left=10 width=60 height=30"#,
    ));
    // The button inside keeps its press and the area around it hears the pointer.
    send(
        &mut display,
        [MouseDown(20, 20, NONE), MouseUp(20, 20, NONE)],
    );
    assert_eq!(heard(&mut display), "down 20,20 up 20,20 press");
    send(
        &mut display,
        [MouseDown(20, 50, NONE), MouseUp(20, 50, NONE)],
    );
    assert_eq!(heard(&mut display), "inner");
    // Without a press, a move goes to the innermost element that handles moves. Windows also
    // sends one when a window under a still pointer changes.
    send(
        &mut display,
        [
            MouseMove(21, 50, NONE, Button::Up),
            MouseMove(21, 50, NONE, Button::Up),
            MouseMove(120, 90, NONE, Button::Up),
            MouseMove(120, 110, NONE, Button::Up),
        ],
    );
    assert_eq!(heard(&mut display), "move 21,50 move 120,90");
    // A press that began below the area stays away from it.
    send(
        &mut display,
        [
            MouseDown(120, 120, NONE),
            drag(120, 90, NONE),
            MouseUp(120, 90, NONE),
        ],
    );
    assert_eq!(heard(&mut display), "");
}

#[test]
fn seeded_an_event_has_the_buttons_and_the_keys() {
    let source = handle()
        .replace("pointerdown=down", "pointerdown=whole")
        .replace("pointermove=move", "pointermove=whole")
        .replace("pointerup=up", "pointerup=whole");
    let mut display = open(&source);
    let shift = Held {
        shift: true,
        ..NONE
    };
    let control = Held {
        control: true,
        ..NONE
    };
    send(&mut display, [MouseMove(29, 20, NONE, Button::Up)]);
    assert_eq!(heard(&mut display), "29,20 -1 0 0 mouse false false false");
    send(&mut display, [MouseDown(30, 20, shift)]);
    assert_eq!(heard(&mut display), "30,20 0 1 0.5 mouse true false false");
    send(&mut display, [drag(60, 20, control)]);
    assert_eq!(heard(&mut display), "60,20 -1 1 0.5 mouse false true false");
    send(&mut display, [MouseUp(60, 20, NONE)]);
    assert_eq!(heard(&mut display), "60,20 0 0 0 mouse false false false");
}

#[test]
fn seeded_what_covers_an_element_keeps_the_pointer_from_it() {
    let mut display = open(&page(
        r#"      box pointerdown=down pointermove=move pointerup=up width=200 height=100
      button press=go position="absolute" top=10 left=10 width=60 height=30:
        text "Over""#,
    ));
    send(
        &mut display,
        [
            MouseMove(20, 20, NONE, Button::Up),
            MouseDown(20, 20, NONE),
            MouseUp(20, 20, NONE),
        ],
    );
    assert_eq!(heard(&mut display), "press");
    // A disabled button hears nothing, as on the web.
    let source = handle().replace("press=go", "press=go disabled=true");
    let mut display = open(&source);
    send(
        &mut display,
        [MouseDown(30, 20, NONE), MouseUp(30, 20, NONE)],
    );
    assert_eq!(heard(&mut display), "");
}

#[test]
fn seeded_an_element_over_a_control_keeps_the_pointer_from_it() {
    let over = |control: &str| {
        page(&format!(
            r##"      column width=200 height=100 position="relative":
{control}
        box pointerdown=down pointerup=up position="absolute" top=0 left=0 width=200 height=100"##
        ))
        .replace(
            "  action go:",
            "  action set(v: number):\n    log = `${log}set `\n  action toggled(v: bool):\n    log = `${log}toggled `\n  action go:",
        )
    };
    let button = "        button \"Delete\" press=go width=100 height=40";
    let slider = r#"        input type="range" min=0 max=100 value=5 input=set aria-label="Level" width=100 height=40"#;
    let label = r#"        label width=100 height=40:
          input type="checkbox" checked=false change=toggled
          text "Loud""#;
    for control in [button, slider, label] {
        let mut display = open(&over(control));
        send(
            &mut display,
            [MouseDown(60, 20, NONE), MouseUp(60, 20, NONE)],
        );
        assert_eq!(heard(&mut display), "down 60,20 up 60,20", "{control}");
    }
}

#[test]
fn seeded_a_waiting_press_does_not_reach_a_replacement() {
    let source = page(
        r#"      if wide == 100:
        box pointerdown=down width=100 height=60
      else:
        box pointerdown=inner width=100 height=60
      button press=narrow testId="swap" position="absolute" top=180 left=100 width=40 height=20:
        text "s""#,
    )
    .replace(
        "  action go:",
        "  action narrow:\n    wide = 60\n  action go:",
    );
    let mut display = open(&source);
    let press = display.targets().capture(MouseDown(20, 20, NONE));
    send(
        &mut display,
        [MouseDown(110, 190, NONE), MouseUp(110, 190, NONE), Expose],
    );
    assert!(display.deliver(press, |frame, _| Ok(frame)).unwrap());
    assert_eq!(heard(&mut display), "");
    send(&mut display, [MouseDown(20, 20, NONE)]);
    assert_eq!(heard(&mut display), "inner");
}

#[test]
fn seeded_an_element_that_moves_under_a_drag_measures_from_its_new_place() {
    let mut display = open(&page(
        r#"      row:
        box width=wide height=40
        box pointerdown=down pointermove=slide pointerup=up width=40 height=40"#,
    ));
    send(&mut display, [MouseDown(110, 10, NONE)]);
    send(&mut display, [drag(70, 10, NONE)]);
    // The first move shifted the element from 100 to 60.
    send(&mut display, [MouseUp(70, 10, NONE)]);
    assert_eq!(heard(&mut display), "down 10,10 slide up 10,10");
}

#[test]
fn seeded_a_wheel_or_a_second_button_leaves_a_drag_alone() {
    let source = page(
        r#"      row:
        scroll width=100 height=100:
          box pointerdown=down pointermove=move pointerup=up width=100 height=400
        scroll width=100 height=100:
          box width=100 height=400"#,
    );
    let second = [
        ("wheel", Wheel(20, 30, 20.)),
        ("button", Context(Some((20, 30)))),
    ];
    for (name, late) in second {
        let mut display = open(&source);
        send(&mut display, [MouseDown(20, 20, NONE), drag(20, 30, NONE)]);
        // The first turn scrolls the page before the engine reads the second message.
        let waiting = [Wheel(20, 30, 20.), late].map(|input| display.targets().capture(input));
        for message in waiting {
            assert!(display.deliver(message, |frame, _| Ok(frame)).unwrap());
        }
        send(&mut display, [drag(20, 50, NONE), MouseUp(20, 60, NONE)]);
        assert_eq!(
            heard(&mut display),
            "down 20,20 move 20,30 move 20,70 up 20,80",
            "{name}"
        );
    }
}

#[test]
fn seeded_a_removed_element_hears_no_end() {
    let source = page(
        r#"      if wide == 100:
        box pointerdown=down pointermove=slide pointerup=up width=40 height=40"#,
    );
    let mut display = open(&source);
    send(
        &mut display,
        [
            MouseDown(10, 10, NONE),
            drag(20, 10, NONE),
            drag(25, 10, NONE),
            MouseUp(25, 10, NONE),
        ],
    );
    assert_eq!(heard(&mut display), "down 10,10 slide");
}

#[test]
fn seeded_a_text_field_keeps_its_press() {
    let mut display = open(&page(
        r#"      box pointerdown=down pointermove=move pointerup=up padding=10 width=200 height=100:
        input value=log aria-label="Name" testId="name" width=100 height=30"#,
    ));
    send(&mut display, [MouseDown(30, 20, NONE)]);
    assert_eq!(display.host.focus(), display.host.find("name"));
    send(&mut display, [drag(150, 80, NONE), MouseUp(150, 80, NONE)]);
    assert_eq!(heard(&mut display), "");
}

/// A page with a slider of 100 units for 0 to 10, inside an element that listens too.
fn slider(level: u32, more: &str) -> String {
    page(&format!(
        r#"      box pointerdown=inner width=100 height=40:
        input type="range" min=0 max=10 value=level input=offer change=keep{more} aria-label="Level" testId="level" width=100 height=40"#
    ))
    .replace("  state wide", &format!("  state level = {level}\n  state wide"))
    .replace(
        "  action go:",
        "  action offer(v: number):\n    log = `${log}input ${v} `\n    level = v\n  action keep(v: number):\n    log = `${log}change ${v} `\n    level = v\n  action go:",
    )
}

const HEARS: &str = " pointerdown=down pointermove=move pointerup=up pointercancel=lost";

#[test]
fn seeded_a_slider_hears_its_press_and_each_new_value() {
    let steps = [
        MouseDown(50, 20, NONE),
        drag(150, 30, NONE),
        drag(160, 30, NONE),
        MouseUp(160, 30, NONE),
    ];
    let mut display = open(&slider(2, HEARS));
    send(&mut display, steps);
    assert_eq!(
        heard(&mut display),
        "down 50,20 input 5 move 150,30 input 10 move 160,30 up 160,30 change 10"
    );
    // The element around a slider hears nothing of its press.
    let mut display = open(&slider(2, ""));
    send(&mut display, steps);
    assert_eq!(heard(&mut display), "input 5 input 10 change 10");
    let level = display.host.find("level");
    display.host.set_focus(level);
    send(&mut display, [Stroke("ArrowLeft", NONE, false)]);
    assert_eq!(heard(&mut display), "input 9 change 9");
}

#[test]
fn seeded_a_drag_back_to_its_start_changes_nothing() {
    let mut display = open(&slider(5, HEARS));
    send(
        &mut display,
        [
            MouseDown(50, 20, NONE),
            drag(100, 20, NONE),
            // As for a window that fits its content.
            Resize((210, 200), 96),
            drag(50, 20, NONE),
            MouseUp(50, 20, NONE),
        ],
    );
    assert_eq!(
        heard(&mut display),
        "down 50,20 move 100,20 input 10 move 50,20 input 5 up 50,20"
    );
}

/// The page can move the slider while the next messages wait.
#[test]
fn seeded_a_drag_follows_a_slider_that_its_own_value_moves() {
    let source = slider(2, HEARS).replace(
        "width=100 height=40:",
        "margin-left=(level == 2 ? 0 : 20) width=100 height=40:",
    );
    let mut display = open(&source);
    let waiting = [
        MouseDown(50, 20, NONE),
        drag(70, 20, NONE),
        MouseUp(120, 20, NONE),
    ]
    .map(|input| display.targets().capture(input));
    for message in waiting {
        assert!(display.deliver(message, |frame, _| Ok(frame)).unwrap());
    }
    assert_eq!(
        heard(&mut display),
        "down 50,20 input 5 move 50,20 input 10 up 100,20 change 10"
    );
}

#[test]
fn seeded_a_lost_slider_ends_without_a_change() {
    // The page keeps its value until `change`.
    let source = slider(0, HEARS).replace("    level = v\n  action keep", "  action keep");
    for interruption in [Cancel, Stroke("Escape", NONE, false)] {
        let mut display = open(&source);
        let thumb = |display: &Display| -> Vec<_> {
            (0..100).map(|x| support::pixel(display, x, 20)).collect()
        };
        let before = thumb(&display);
        send(&mut display, [MouseDown(50, 20, NONE), drag(100, 20, NONE)]);
        assert_ne!(thumb(&display), before);
        send(
            &mut display,
            [interruption, drag(20, 20, NONE), MouseUp(20, 20, NONE)],
        );
        assert_eq!(thumb(&display), before);
        let log = "down 50,20 input 5 move 100,20 input 10 lost 100,20";
        assert_eq!(heard(&mut display), log);
    }
    // The page takes the slider away, or keeps the person from it.
    let gone = slider(2, HEARS)
        .replace(
            "      box pointerdown",
            "      if level != 10:\n        box pointerdown",
        )
        .replace("        input type", "          input type");
    let held = |more: &str| slider(2, &format!("{HEARS}{more}"));
    let disabled = held(" disabled=(level == 10)");
    let hidden = held(" display=(level == 10 ? \"none\" : \"flex\")");
    let covered = held("")
        .replace(
            "testId=\"level\" width=100 height=40",
            "testId=\"level\" width=100 height=40\n      dialog id=\"ask\" aria-label=\"Ask\":\n        text \"Ask\"",
        )
        .replace(
            "    level = v\n  action keep",
            "    level = v\n    if v == 10:\n      showModal(\"ask\")\n  action keep",
        );
    let lost = " lost 100,20";
    for (source, end) in [
        (gone, ""),
        (disabled, lost),
        (hidden, lost),
        (covered.clone(), lost),
    ] {
        let mut display = open(&source);
        send(
            &mut display,
            [
                MouseDown(50, 20, NONE),
                drag(100, 20, NONE),
                drag(20, 20, NONE),
                MouseUp(20, 20, NONE),
            ],
        );
        let log = format!("down 50,20 input 5 move 100,20 input 10{end}");
        // The page behind a dialog cannot clear its log.
        let heard = display.host.text("log").unwrap();
        assert_eq!(heard.trim_end(), log);
    }
    // The action for the press takes the slider away before it has sent a value.
    for act in ["level = 0", "showModal(\"ask\")"] {
        let source = covered
            .replace(
                "  action offer",
                &format!("  action begin(e: PointerEvent):\n    {act}\n  action offer"),
            )
            .replace(
                "pointerdown=down",
                "display=(level == 0 ? \"none\" : \"flex\") pointerdown=begin",
            );
        let mut display = open(&source);
        send(
            &mut display,
            [MouseDown(50, 20, NONE), MouseUp(50, 20, NONE)],
        );
        assert_eq!(display.host.text("log").unwrap(), "lost 50,20 ", "{act}");
    }
}

/// Kept rows would lose which controls lie under the element that listens.
#[test]
fn seeded_rows_that_listen_are_painted_again() {
    for (event, kept) in [("", true), (" pointerdown=down", false)] {
        let display = open(&format!(
            r#"component App:
  state x = 0
  action down(e: PointerEvent):
    x = e.offsetX
  view:
    scroll width=200 height=200:
      box{event} width=100 height=400:
        text `${{x}}`"#
        ));
        let painted = display.host.stage_static_layers::<true>(Vec::new(), None);
        assert_eq!(painted.has_only_readonly_rows(), kept, "{event}");
    }
}

/// The region that the Windows guide draws over a picture of the displays.
#[test]
fn seeded_the_region_of_the_guide_follows_the_mouse() {
    let guide = include_str!("fixtures/region.contract");
    let mut display = open(&guide.replace("size=1", "size=2"));
    let marked = |display: &Display, places: [(i32, i32); 4]| {
        places.map(|(x, y)| support::pixel(display, x, y) != 0xffffff)
    };
    let corners = [(99, 99), (100, 100), (149, 119), (150, 120)];
    assert_eq!(marked(&display, corners), [false; 4]);
    send(
        &mut display,
        [MouseDown(100, 100, NONE), drag(150, 120, NONE)],
    );
    assert_eq!(marked(&display, corners), [false, true, true, false]);
    // Up and to the left of the press.
    send(&mut display, [drag(40, 50, NONE)]);
    let corners = [(39, 49), (40, 50), (99, 99), (100, 100)];
    assert_eq!(marked(&display, corners), [false, true, true, false]);
    // Out of the window.
    send(&mut display, [drag(-20, 50, NONE), MouseUp(-20, 50, NONE)]);
    let texts = display.host.snapshot().rows::<exact_scene::Text>();
    assert!(texts.iter().any(|(_, t)| t.1 == "240 by 100 pixels"));
}

#[test]
fn seeded_a_scroll_bar_keeps_the_pointer() {
    let mut display = open(&page(
        r#"      scroll width=100 height=100:
        box pointerdown=down pointermove=move pointerup=up width=100 height=400"#,
    ));
    // Beside the thumb, a press moves one page.
    send(
        &mut display,
        [MouseDown(94, 80, NONE), MouseUp(94, 80, NONE)],
    );
    assert_eq!(display.host.presented().unwrap().scrollers[0].offset, 90.);
    assert_eq!(heard(&mut display), "");
    send(&mut display, [Wheel(20, 20, -400.)]);
    send(
        &mut display,
        [
            MouseDown(94, 10, NONE),
            drag(94, 40, NONE),
            MouseUp(94, 40, NONE),
        ],
    );
    assert!(display.host.presented().unwrap().scrollers[0].offset > 0.);
    assert_eq!(heard(&mut display), "");
}

#[test]
fn nested_press_can_stop_at_the_child() {
    for (stop, expected) in [("stopPropagation()", "C"), ("", "CP")] {
        let mut display = open(&format!(
            r#"component App:
  state log = ""
  action child:
    log = `${{log}}C`
    {stop}
  action parent:
    log = `${{log}}P`
  view:
    button press=parent aria-label="Parent":
      button "Child" press=child testId="child"
      button "Plain" testId="plain"
      text log testId="log"
"#
        ));
        support::click(&mut display, "child");
        assert_eq!(display.host.text("log").unwrap(), expected);
        support::click(&mut display, "plain");
        assert_eq!(display.host.text("log").unwrap(), format!("{expected}P"));
    }
}

#[cfg(windows)]
#[test]
fn adjacent_display_pixels_press_the_same_cell_at_distinct_offsets() {
    let mut display = support::painted(
        r#"component App:
  state x = -1
  state cell = -1
  action down(e: PointerEvent):
    cell = e.offsetX
  action sample(e: MouseEvent):
    x = e.offsetX
  view:
    column:
      button "Pick" pointerdown=down press=sample width=1 height=30 padding=0
      text `${cell}` testId="cell"
      text `${x}` testId="log"
"#,
        144,
    );
    for pixel in [0, 1] {
        send(
            &mut display,
            [MouseDown(pixel, 5, NONE), MouseUp(pixel, 5, NONE)],
        );
        assert_eq!(display.host.text("cell").unwrap(), "0");
        let offset = display.host.text("log").unwrap().parse::<f32>().unwrap();
        assert_eq!((offset * 1.5).round() as i32, pixel);
    }
}

#[test]
fn parent_reads_press_in_its_own_padding_box() {
    let mut display = open(
        r#"component App:
  state log = ""
  action child:
    preventDefault()
  action parent(e: MouseEvent):
    log = `${e.offsetX},${e.offsetY},${e.target},${e.defaultPrevented}`
  view:
    column:
      button press=parent padding=12 aria-label="Parent":
        button "Child" id="inner" press=child testId="child"
      text log testId="log"
"#,
    );
    let (x, y) = support::middle(&display, "child");
    support::click(&mut display, "child");
    assert_eq!(
        display.host.text("log").unwrap(),
        format!("{x},{y},inner,true")
    );
}

#[test]
fn buttons_without_handlers_and_dialog_commands_bubble() {
    let mut logs = Vec::new();
    for action in ["", "press=child", "press=stop"] {
        let mut display = open(&format!(
            r#"component App:
  state log = ""
  action parent:
    log = `${{log}}P`
  action child:
    log = `${{log}}C`
  action stop:
    log = `${{log}}S`
    stopPropagation()
  view:
    column:
      button press=parent aria-label="Parent":
        button "Plain" testId="plain"
        button "Open" {action} commandfor="ask" command="show-modal" testId="open"
      dialog id="ask" aria-label="Ask":
        button "Done" commandfor="ask" command="close" testId="done"
      text log testId="log"
"#
        ));
        support::click(&mut display, "plain");
        support::click(&mut display, "open");
        support::click(&mut display, "done");
        logs.push(display.host.text("log").unwrap_or_default().to_owned());
    }
    assert_eq!(logs, ["PP", "PCP", "PS"]);
}

#[test]
fn a_keyboard_press_keeps_the_target_at_the_parent() {
    let mut display = open(
        r#"component App:
  state log = ""
  action parent(e: MouseEvent):
    log = `${e.target}:${e.detail}:${e.pointerType}`
  view:
    column:
      button press=parent id="outer" aria-label="Parent":
        button "Plain" id="inner" testId="plain"
      text log testId="log"
"#,
    );
    display.host.set_focus(display.host.find("plain"));
    send(&mut display, [Stroke("Enter", NONE, false)]);
    assert_eq!(display.host.text("log").as_deref(), Some("inner:0:"));
}

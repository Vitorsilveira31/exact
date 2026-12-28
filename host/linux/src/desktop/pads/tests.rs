use super::super::layers::tests::{in_window, labelled, Hand};
use super::*;
use std::{fs::File, io::Write, time::Duration};

/// Each test runs its window in a process of its own.
pub(super) fn folder() -> PathBuf {
    std::env::temp_dir().join(format!("exact-pads-{}", std::process::id()))
}

/// A pipe stands for an Xbox controller, because a virtual device needs the rights of root.
pub(super) fn describe(device: &OwnedFd) -> Option<Pad> {
    Pad::describe(device).or_else(|| Some(Pad::default()))
}

fn event(kind: u16, code: u16, value: i32) -> Vec<u8> {
    let mut bytes = vec![0; TIME];
    bytes.extend(kind.to_ne_bytes());
    bytes.extend(code.to_ne_bytes());
    bytes.extend(value.to_ne_bytes());
    bytes
}

/// Connect a controller. It leaves when the file closes.
fn connect(name: &str) -> File {
    let path = folder().join(name);
    let made = std::process::Command::new("mkfifo").arg(&path).status();
    assert!(made.unwrap().success());
    File::options().read(true).write(true).open(path).unwrap()
}

const CARDS: &str = r#"component App:
  state good = 0
  state again = 0
  state locked = false
  state draft = ""
  action pass:
    good = good + 1
  action fail:
    again = again + 1
  action lock:
    locked = !locked
  view:
    column gap=8 padding=8:
      button "Good" aria-keyshortcuts="GamepadA 3 GamepadDPadRight" press=pass disabled=locked
      button "Again" aria-keyshortcuts="GamepadX" press=fail
      button "Lock" press=lock
      button "Ask" commandfor="ask" command="show-modal"
      input bind=draft aria-label="Draft" width=200
      text `${good} good, ${again} again`
      text (locked ? "Locked" : "Free")
      dialog id="ask" aria-label="Question":
        button "Close" commandfor="ask" command="close"
"#;

async fn use_a_controller() {
    std::fs::create_dir(folder()).unwrap();
    let mut pad = connect("event7");
    let hand = Hand::opened("0 good, 0 again").await;
    let root = hand.0.clone().upcast::<Widget>();
    let press = |pad: &mut File, code| {
        for value in [1, 0] {
            pad.write_all(&event(KEY, code, value)).unwrap();
            pad.write_all(&event(SYN, 0, 0)).unwrap();
        }
    };
    let button = |text: &str| {
        let label = labelled(&root, text).unwrap();
        label.ancestor(Button::static_type()).unwrap()
    };
    button("Good").grab_focus();

    // X follows A through one queue. When it has counted, A has counted as often as it will.
    press(&mut pad, BTN_SOUTH);
    press(&mut pad, BTN_NORTH);
    hand.shows("1 good, 1 again").await;

    // A disabled button takes nothing.
    hand.click("1", "Lock").await;
    hand.shows("Locked").await;
    press(&mut pad, BTN_SOUTH);
    press(&mut pad, BTN_NORTH);
    hand.shows("1 good, 2 again").await;
    hand.click("1", "Lock").await;
    hand.shows("Free").await;

    // A dialog covers the page.
    hand.click("1", "Ask").await;
    hand.shows("Close").await;
    press(&mut pad, BTN_SOUTH);
    quiet().await;
    hand.click("1", "Close").await;
    for _ in 0..250 {
        if labelled(&root, "Close").is_none() {
            break;
        }
        quiet().await;
    }
    press(&mut pad, BTN_NORTH);
    hand.shows("1 good, 3 again").await;

    // A field with the focus keeps the controller.
    let field = labelled(&root, "").unwrap();
    field.grab_focus();
    press(&mut pad, BTN_SOUTH);
    quiet().await;
    button("Good").grab_focus();
    press(&mut pad, BTN_NORTH);
    hand.shows("1 good, 4 again").await;

    // Another controller connects after the first leaves.
    drop(pad);
    std::fs::remove_file(folder().join("event7")).unwrap();
    let mut pad = connect("event7");
    for value in [1, 0] {
        pad.write_all(&event(ABS, ABS_HAT0X, value)).unwrap();
    }
    hand.shows("2 good, 4 again").await;
    hand.key("3").await;
    hand.shows("3 good, 4 again").await;
    std::fs::remove_dir_all(folder()).unwrap();
    hand.0.close();
}

/// Let the window read what the controller sent, before the page changes again.
async fn quiet() {
    glib::timeout_future(Duration::from_millis(100)).await;
}

#[test]
#[ignore = "requires an isolated X11 display with xdotool"]
fn a_controller_button_presses_the_page_once() {
    let name = "pads::tests::a_controller_button_presses_the_page_once";
    in_window(name, contract::compile(CARDS).unwrap(), use_a_controller());
}

fn bits<const N: usize>(codes: &[u16]) -> [u8; N] {
    let mut bits = [0; N];
    for code in codes {
        bits[usize::from(code / 8)] |= 1 << (code % 8);
    }
    bits
}

#[test]
fn a_controller_reports_each_press_by_the_name_of_its_button() {
    let pad = |keys: &[u16], axes: &[u16], vendor| {
        let range = |axis| Some(if axis == ABS_Z { [0, 1023] } else { [0, 255] });
        Pad::new(&bits::<96>(keys), &bits::<8>(axes), vendor, range)
    };
    // A keyboard and a mouse.
    assert!(pad(&[30], &[], 0).is_none());
    assert!(pad(&[0x110], &[0, 1], 0).is_none());

    let axes = [ABS_Z, ABS_RX, ABS_RZ, ABS_HAT0X, ABS_HAT0Y];
    let mut xbox = pad(&[BTN_SOUTH, BTN_NORTH, BTN_WEST], &axes, 0x045e).unwrap();
    assert_eq!(xbox.event(KEY, BTN_NORTH, 1), Some("GamepadX"));
    assert_eq!(xbox.event(KEY, BTN_WEST, 1), Some("GamepadY"));
    for vendor in [0x054c, 0x057e] {
        let mut other = pad(&[BTN_SOUTH], &[], vendor).unwrap();
        assert_eq!(other.event(KEY, BTN_NORTH, 1), Some("GamepadY"));
        assert_eq!(other.event(KEY, BTN_WEST, 1), Some("GamepadX"));
    }

    // A trigger presses once past half of its travel, and again after it came back.
    let left = Some("GamepadLeftTrigger");
    let travel = [
        (400, None),
        (600, left),
        (500, None),
        (700, None),
        (100, None),
        (1023, left),
    ];
    for (value, pressed) in travel {
        assert_eq!(xbox.event(ABS, ABS_Z, value), pressed, "{value}");
    }
    // A trigger that only reports up and down.
    let keys = bits::<96>(&[BTN_SOUTH]);
    let mut short = Pad::new(&keys, &bits::<8>(&axes), 0, |_| Some([0, 1])).unwrap();
    for pressed in [left, left] {
        assert_eq!(short.event(ABS, ABS_Z, 1), pressed);
        assert_eq!(short.event(ABS, ABS_Z, 0), None);
    }
    // The D-pad goes from one side to the other in one event.
    assert_eq!(xbox.event(ABS, ABS_HAT0X, -1), Some("GamepadDPadLeft"));
    assert_eq!(xbox.event(ABS, ABS_HAT0X, 1), Some("GamepadDPadRight"));
    assert_eq!(xbox.event(ABS, ABS_HAT0X, 0), None);
    // One press that arrives as a key and as an axis.
    assert_eq!(xbox.event(KEY, 0x222, 1), Some("GamepadDPadLeft"));
    assert_eq!(xbox.event(ABS, ABS_HAT0X, -1), None);

    // Lost events can hide the release of a button.
    assert_eq!(xbox.event(KEY, BTN_SOUTH, 1), Some("GamepadA"));
    assert_eq!(xbox.event(KEY, BTN_SOUTH, 1), None);
    assert_eq!(xbox.event(SYN, SYN_DROPPED, 0), None);
    assert_eq!(xbox.event(KEY, BTN_SOUTH, 1), Some("GamepadA"));
    assert_eq!(xbox.event(ABS, ABS_Z, 1000), None);

    // Here Z and RZ are the right stick, which rests in the middle.
    let mut plain = pad(&[BTN_SOUTH], &[ABS_Z, ABS_RZ], 0).unwrap();
    assert_eq!(plain.event(ABS, ABS_RZ, 255), None);
    // The shortcuts know every name.
    for code in (0x130..0x13f).chain(0x220..0x224) {
        if let Some(name) = plain.button(code) {
            assert!(exact_stdlib::shortcut::names_gamepad(name), "{name}");
        }
    }
}

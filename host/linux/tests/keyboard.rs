//! Text entry on a keypad, through the system's keyboard (LLP 1231 D8).
mod support;
use exact_linux::{Direction, Host, Key, Keys, Typed};
use std::cell::RefCell;
use std::rc::Rc;
use support::{KEYPAD, SMALL};

const PAGE: &str = r#"component App
  state address = ""
  state inputs = 0
  action edit(v: string)
    address = v
    inputs = inputs + 1
  action clear
    address = ""
  task timer mount
    after(1000, clear)
  view
    column gap=4 padding=8
      input value=address input=edit aria-label="Address" placeholder="Host" testId="field"
      text address testId="shown"
      text `${inputs}` testId="inputs"
"#;

/// A keyboard that records what it was asked and keeps the text to give.
#[derive(Default)]
struct Asked {
    titles: Vec<(String, String)>,
    typed: Option<Typed>,
}

fn boot() -> (Host, Rc<RefCell<Asked>>) {
    boot_page(PAGE)
}

fn boot_page(page: &str) -> (Host, Rc<RefCell<Asked>>) {
    let plan = contract::compile(page).unwrap_or_else(|e| panic!("{e:?}"));
    let mut host: Host = Host::boot(plan, "/", (), (), SMALL).unwrap();
    host.keys_are(Keys::Keypad(KEYPAD));
    let asked = Rc::new(RefCell::new(Asked::default()));
    let record = asked.clone();
    host.keyboard_with(Box::new(move |title, text, typed| {
        let mut asked = record.borrow_mut();
        asked.titles.push((title.to_string(), text.to_string()));
        asked.typed = Some(typed);
    }));
    host.frame().unwrap();
    host.key(Key::Arrow(Direction::Down)).unwrap();
    host.frame().unwrap();
    assert_eq!(host.focus(), host.find("field"));
    (host, asked)
}

/// Put the keyboard away with `text`, from another thread, and show what follows.
fn put_away(host: &mut Host, asked: &Rc<RefCell<Asked>>, text: Option<&'static str>) {
    let typed = asked.borrow_mut().typed.take().unwrap();
    let worker = move || typed.give(text.map(str::to_string));
    std::thread::spawn(worker).join().unwrap();
    host.settle().unwrap();
    host.frame().unwrap();
}

#[test]
fn ok_on_a_field_asks_the_keyboard_and_types_what_it_gives() {
    let (mut host, asked) = boot();
    host.key(Key::Ok).unwrap();
    assert_eq!(
        asked.borrow().titles,
        [("Address".to_string(), String::new())]
    );
    host.key(Key::Ok).unwrap();
    assert_eq!(
        asked.borrow().titles.len(),
        1,
        "the keyboard is up: it is not asked again"
    );
    put_away(&mut host, &asked, Some("192.0.2.1"));
    assert_eq!(
        host.text("shown").as_deref(),
        Some("192.0.2.1"),
        "the page's handler ran"
    );
    host.key(Key::Ok).unwrap();
    let again = asked.borrow().titles[1].clone();
    assert_eq!(
        again,
        ("Address".to_string(), "192.0.2.1".to_string()),
        "it opens on the field's text"
    );
}

#[test]
fn a_keyboard_put_away_with_nothing_types_nothing() {
    let (mut host, asked) = boot();
    host.key(Key::Ok).unwrap();
    put_away(&mut host, &asked, None);
    assert_eq!(host.text("shown").unwrap_or_default(), "");
    host.key(Key::Ok).unwrap();
    drop(asked.borrow_mut().typed.take());
    host.settle().unwrap();
    host.key(Key::Ok).unwrap();
    assert_eq!(
        asked.borrow().titles.len(),
        3,
        "a keyboard that was dropped is put away too"
    );
}

#[test]
fn with_no_keyboard_ok_on_a_field_does_nothing() {
    let plan = contract::compile(PAGE).unwrap();
    let mut host: Host = Host::boot(plan, "/", (), (), SMALL).unwrap();
    host.keys_are(Keys::Keypad(KEYPAD));
    host.frame().unwrap();
    host.key(Key::Arrow(Direction::Down)).unwrap();
    host.key(Key::Ok).unwrap();
    assert_eq!(host.text("shown").unwrap_or_default(), "");
}

/// What the keyboard inserted is cut to the field's `maxlength`, counted in UTF-16 units.
/// A longer text that the app set can be shortened and takes no more, and a text that is
/// left as it was sends no input.
#[test]
fn the_keyboards_text_keeps_the_fields_maxlength() {
    for (value, given, kept, inputs) in [
        ("", "abcdef", "abcd", "1"),
        ("", "abc\u{1f98a}", "abc", "1"),
        ("ad", "abbbd", "abbd", "1"),
        ("abcdefgh", "abcdefg", "abcdefg", "1"),
        ("abcdefgh", "abcdefghi", "abcdefgh", "0"),
    ] {
        let (mut host, asked) = boot_page(&limited(value));
        host.key(Key::Ok).unwrap();
        put_away(&mut host, &asked, Some(given));
        assert_eq!(host.text("shown").as_deref(), Some(kept), "{given}");
        assert_eq!(host.field_text(host.find("field").unwrap()), kept);
        assert_eq!(host.text("inputs").as_deref(), Some(inputs), "{given}");
    }
}

/// The keyboard's text was made of the text it opened on, so a newer value of the app stays,
/// also one that no frame has shown yet. The next text is typed.
#[test]
fn a_late_text_leaves_a_newer_value_of_the_app() {
    // The keyboard gives its text after the first change is shown, before it is shown, or
    // when only a change before it is shown.
    for (times, shown) in [
        (vec![1000.0], true),
        (vec![1000.0], false),
        (vec![1000.0, 2000.0], false),
    ] {
        let (mut host, asked) = boot_page(LATE);
        host.key(Key::Ok).unwrap();
        for &time in &times {
            host.wake(time).unwrap();
        }
        if shown {
            host.frame().unwrap();
        }
        put_away(&mut host, &asked, Some("late"));
        host.frame().unwrap();
        let newest = format!("app {}", times.len());
        assert_eq!(
            host.text("shown"),
            Some(newest.clone()),
            "{times:?} {shown}"
        );
        assert_eq!(host.field_text(host.find("field").unwrap()), newest);
        assert_eq!(host.text("inputs").as_deref(), Some("0"));
        host.key(Key::Ok).unwrap();
        put_away(&mut host, &asked, Some("current"));
        assert_eq!(host.text("shown").as_deref(), Some("current"));
        assert_eq!(host.text("inputs").as_deref(), Some("1"));
    }
}

/// A page that changes with every frame always has a next frame waiting. It takes the text and
/// opens the keyboard again.
#[test]
fn a_page_that_changes_with_every_frame_takes_the_text() {
    let page = PAGE
        .replace(
            "  action clear\n    address = \"\"",
            "  state ticks = 0\n  action tick\n    ticks = ticks + 1",
        )
        .replace("after(1000, clear)", "every(10, tick)")
        .replace("${inputs}", "${ticks}");
    let (mut host, asked) = boot_page(&page);
    host.key(Key::Ok).unwrap();
    let mut now = 0.;
    let mut tick = |host: &mut Host| {
        now += 10.;
        host.wake(now).unwrap();
    };
    tick(&mut host);
    let typed = asked.borrow_mut().typed.take().unwrap();
    typed.give(Some("text".into()));
    for _ in 0..4 {
        tick(&mut host);
        host.frame().unwrap();
    }
    assert_eq!(host.text("inputs").as_deref(), Some("5"));
    assert_eq!(host.text("shown").as_deref(), Some("text"));
    host.key(Key::Ok).unwrap();
    assert_eq!(asked.borrow().titles.len(), 2);
}

/// A field that is mounted again under the same `id` and with the same text is another field.
#[test]
fn a_late_text_is_not_typed_into_a_field_that_is_gone_or_mounted_again() {
    for times in [vec![3000.0], vec![3000.0, 4000.0]] {
        let (mut host, asked) =
            boot_page(&LATE.replace("after(1000, first)", "after(9000, first)"));
        host.key(Key::Ok).unwrap();
        for &time in &times {
            host.wake(time).unwrap();
            host.frame().unwrap();
        }
        assert_eq!(host.find("field").is_some(), times.len() == 2);
        put_away(&mut host, &asked, Some("late"));
        assert_eq!(host.text("shown").unwrap_or_default(), "");
        assert_eq!(host.text("inputs").as_deref(), Some("0"));
    }
}

/// The app changes the text twice, then removes the field and mounts it again.
const LATE: &str = r#"component App
  state address = ""
  state inputs = 0
  state open = true
  action edit(v: string)
    address = v
    inputs = inputs + 1
  action first
    address = "app 1"
  action second
    if address != "":
      address = "app 2"
  action toggle
    open = !open
  task one mount
    after(1000, first)
  task two mount
    after(2000, second)
  task three mount
    after(3000, toggle)
  task four mount
    after(4000, toggle)
  view
    column gap=4 padding=8
      if open:
        input value=address input=edit aria-label="Address" testId="field"
      text address testId="shown"
      text `${inputs}` testId="inputs"
"#;

/// [`PAGE`] with `value` in its field, and the field's `maxlength` 4.
fn limited(value: &str) -> String {
    PAGE.replace(
        "address = \"\"\n  state",
        &format!("address = \"{value}\"\n  state"),
    )
    .replace("input=edit", "input=edit maxlength=4")
}

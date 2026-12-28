//! Pages that say how they come in and go away.
use super::zoom::{play, write};
use exact_android::page_motion::PAGE_MOTION_TAIL_MAGIC;
use exact_motion::{Property, Value};

/// Each route differs in one thing: its blocks, how it is presented, or a field in it.
const PAGES: &str = r##"
routes nav:
  home "/":
    fade "/fade"
    rise "/rise"
    cut "/cut"
    enter "/enter"
    leave "/leave"
    camera "/camera"
    note "/note"
    plain "/plain"
  notfound

keyframes appear:
  from opacity=0
keyframes vanish:
  to opacity=0
keyframes grow:
  from opacity=0.5 translate="8px 50%" scale="0.5 2" rotate="90deg"
keyframes sink:
  to translate="0px 100%"

style Fades:
  ::view-transition-new:
    animation="appear 200ms linear both"
  ::view-transition-old:
    animation="vanish 100ms linear both"
style Rises:
  ::view-transition-new:
    animation="grow 400ms linear both"
  ::view-transition-old:
    animation="sink 200ms linear both"
style Cuts:
  ::view-transition-new:
    animation="none"
  ::view-transition-old:
    animation="none"
style Enters:
  ::view-transition-new:
    animation="appear 200ms linear both"
style Leaves:
  ::view-transition-old:
    animation="vanish 100ms linear both"

component App:
  action show(url: string):
    nav = push(nav, url)
  view:
    column width="100%" height="100%" navigationKey=`${top(nav).id}` navigationBack="back":
      for e in stack(nav) key=e.id:
        column class=(e.name == "home" || e.name == "plain" ? none : e.name == "rise" ? Rises : e.name == "cut" ? Cuts : e.name == "enter" ? Enters : e.name == "leave" ? Leaves : Fades) navigationKey=`${e.id}` navigationPresentation=(e.name == "camera" || e.name == "leave" ? "fullscreen" : "") position="absolute" inset=0:
          text e.name
          if e.name == "note":
            input aria-label="Note" testId="field"
          for name in ["fade", "rise", "cut", "enter", "leave", "camera", "note", "plain"] key=name:
            button press=show(`/${name}`) testId=name:
              text name
"##;

const STEPS: [&str; 17] = [
    "open", "fade", "back", "rise", "back", "cut", "back", "enter", "back", "leave", "back",
    "camera", "back", "note", "back", "plain", "back",
];

fn steps(source: &str) -> Vec<(&'static str, (), Vec<u8>)> {
    play(source, &STEPS.map(|step| (step, ())))
}

/// How a page looks every 10 ms, as the test's sampler reads it.
fn looks(name: &str, text: &str) -> Vec<u8> {
    let plan = contract::compile(PAGES).unwrap();
    let list = exact_core_plan::named_animations(&plan, text).unwrap();
    let animation = &list.0[0];
    let mut out = Vec::new();
    for at in 0..=40 {
        let value = |property, rest| {
            let value = animation.sample(f64::from(at) / 100., property, rest);
            value.unwrap_or(rest)
        };
        let place = value(Property::Translate, Value::four(0., 0., 0., 0.));
        let scale = value(Property::Scale, Value::new(1., 1.));
        let turn = value(Property::Rotate, Value::scalar(0.)).x;
        let opacity = value(Property::Opacity, Value::scalar(1.)).x;
        for number in [
            place.x, place.y, place.z, place.w, scale.x, scale.y, turn, opacity,
        ] {
            out.extend_from_slice(&f64::to_le_bytes(number));
        }
    }
    assert_eq!(animation.name, name);
    out
}

/// The looks and then the changes, as `PageKeyframesTest` reads them.
pub(super) fn fixture() -> Vec<u8> {
    let named = [
        ("appear", "appear 200ms linear both"),
        ("vanish", "vanish 100ms linear both"),
        ("grow", "grow 400ms linear both"),
        ("sink", "sink 200ms linear both"),
    ];
    let looks = named.map(|(name, text)| (name, (), looks(name, text)));
    let mut out = write(&looks, |()| b"look");
    out.extend(write(&steps(PAGES), |()| b"change"));
    out
}

fn sends_motion(delta: &[u8]) -> bool {
    let magic = PAGE_MOTION_TAIL_MAGIC.to_le_bytes();
    delta.windows(magic.len()).any(|bytes| bytes == magic)
}

#[test]
fn only_a_page_with_blocks_sends_how_it_moves() {
    let sent = |source: &str| -> Vec<_> {
        let steps = steps(source);
        let moves = steps.iter().filter(|(.., delta)| sends_motion(delta));
        moves.map(|(step, ..)| *step).collect()
    };
    assert_eq!(
        sent(PAGES),
        ["fade", "rise", "cut", "enter", "leave", "camera", "note"]
    );
    let class = PAGES.split_once("class=(").unwrap().1;
    let class = class.split_once(") ").unwrap().0;
    let plain = PAGES.replace(&format!("class=({class}) "), "");
    assert_eq!(sent(&plain), Vec::<&str>::new());
}

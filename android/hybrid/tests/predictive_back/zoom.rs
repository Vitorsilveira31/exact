//! A pushed page that grows out of the element its `navigationSource` names.
use super::*;
use exact_android::entries_delta::ROUTE_SOURCES_TAIL_MAGIC;

/// Photos of 100 by 80 in a list 400 high, each of which opens its page. The second page has a
/// Back button of its own.
const PHOTOS: &str = r##"
routes nav:
  home "/"
  photo "/photo/:id"
  note "/note/:id"

component App:
  action close:
    nav = back(nav)
  action show(id: number):
    nav = push(nav, path("photo", `${id}`))
  action swap:
    nav = replace(nav, "/photo/2")
  action write:
    nav = push(nav, "/note/1")
  view:
    column width="100%" height="100%" navigationBack="back":
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}` navigationSource=(e.name == "home" ? "" : `photo-${e.params.id}`) position="absolute" inset=0:
          if e.name == "home":
            scroll height=400 testId="photos":
              for n in range(9) key=n:
                button id=`photo-${n}` press=show(n) testId=`photo-${n}` width=100 height=80 border-radius=10:
                  text `${n}`
            button press=write testId="write":
              text "Write"
          elif e.name == "note":
            input aria-label="Note" testId="note"
          else:
            if e.params.id == "2":
              button id="back" press=close:
                text "Back"
            text `Photo ${e.params.id}` testId="title"
            button press=show(3) testId="next":
              text "Next"
            button press=swap testId="swap":
              text "Swap"
"##;

/// Each step's change, and the photo that its page grows out of.
fn steps(source: &str) -> Vec<(&'static str, Option<u8>, Vec<u8>)> {
    let photos = [
        ("open", None),
        ("photo-2", Some(2)),
        ("next", None),
        ("back", None),
        ("back", None),
        ("photo-1", Some(1)),
        ("swap", None),
        ("back", None),
        ("photo-3", Some(3)),
        ("back", None),
        ("photo-8", None),
        ("back", None),
        ("write", None),
    ];
    play(source, &photos)
}

/// The change that each step sends, beside what the test expects of it.
pub(super) fn play<T: Copy>(
    source: &str,
    steps: &[(&'static str, T)],
) -> Vec<(&'static str, T, Vec<u8>)> {
    let mut session = boot_session(source);
    let mut mirror = Mirror::default();
    let mut now = 0;
    let change = |&(step, expected): &(&'static str, T)| {
        now += 10;
        match step {
            "open" => {}
            "back" => assert!(session.back(now)),
            _ => {
                let id = mirror.by_test_id(step).expect(step);
                let generation = mirror.nodes[&id].generation;
                assert!(
                    session.press(mirror.revision, id, generation, now),
                    "{step}"
                );
            }
        }
        let delta = session.take_and_acknowledge_delta().expect(step);
        assert_eq!(session.last_error(), "", "{step}");
        mirror.apply(&delta);
        (step, expected, delta)
    };
    steps.iter().map(change).collect()
}

fn names_sources(delta: &[u8]) -> bool {
    let magic = ROUTE_SOURCES_TAIL_MAGIC.to_le_bytes();
    delta.windows(magic.len()).any(|bytes| bytes == magic)
}

#[test]
fn only_a_page_whose_source_is_beneath_it_sends_one() {
    let named: Vec<_> = steps(PHOTOS)
        .iter()
        .map(|(step, _, delta)| (*step, names_sources(delta)))
        .collect();
    let expected = [
        ("open", false),
        ("photo-2", true),
        ("next", true),
        ("back", true),
        ("back", false),
        ("photo-1", true),
        ("swap", true),
        ("back", false),
        ("photo-3", true),
        ("back", false),
        ("photo-8", true),
        ("back", false),
        ("write", true),
    ];
    assert_eq!(named, expected);
    let plain = PHOTOS.replace(
        r#"navigationSource=(e.name == "home" ? "" : `photo-${e.params.id}`) "#,
        "",
    );
    assert_ne!(plain, PHOTOS);
    for (step, _, delta) in steps(&plain) {
        assert!(!names_sources(&delta), "{step}");
    }
}

/// The changes as `RouteZoomTest` reads them.
pub(super) fn fixture() -> Vec<u8> {
    write(&steps(PHOTOS), |photo| photo.as_slice())
}

pub(super) fn write<T>(steps: &[(&str, T, Vec<u8>)], expected: impl Fn(&T) -> &[u8]) -> Vec<u8> {
    let mut out = Vec::new();
    for (step, value, delta) in steps {
        for bytes in [step.as_bytes(), expected(value), delta] {
            out.extend_from_slice(&(bytes.len() as u32).to_le_bytes());
            out.extend_from_slice(bytes);
        }
    }
    out
}

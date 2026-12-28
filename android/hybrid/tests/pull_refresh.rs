//! Pull to refresh on Android's wire.
#![cfg(exact_native)]

mod wire;

use exact_android::{FixedMeasure, Session, FLAG_REFRESH as HEARS, FLAG_REFRESHING as SHOWS};
use exact_engine_api::{SafeAreaInsets, DEFAULT_VIEWPORT};
use exact_scene::{flag, NativeEvent};

const DECKS: &str = r##"component App:
  state loading = false
  state hears = true
  state heard = 0
  action reload:
    loading = true
    heard = heard + 1
  action finish:
    loading = false
  action swap:
    hears = !hears
  view:
    column accent-color="#aa3300":
      if hears:
        list refresh=reload refreshing=loading height=200 testId="decks":
          text "Deck 1" height=400
      else:
        list height=200 testId="plain":
          text "Deck 1" height=400
      scroll refresh=reload disabled=true height=200 testId="disabled":
        text "Deck 2"
      scroll refreshing=true height=200 testId="shows":
        text "Deck 3"
      button "Finish" press=finish testId="finish"
      button "Swap" press=swap testId="swap"
      text `${heard}` testId="heard"
"##;

struct Page {
    session: Session,
    scene: wire::Mirror,
}

impl Page {
    fn apply(&mut self) {
        while let Some(delta) = self.session.take_and_acknowledge_delta() {
            self.scene.apply(&delta);
        }
    }

    fn node(&self, name: &str) -> (u32, wire::Node) {
        let id = self.scene.by_test_id(name).unwrap();
        (id, self.scene.nodes[&id].clone())
    }

    fn flags(&self, name: &str) -> u32 {
        self.node(name).1.flags & (HEARS | SHOWS)
    }

    fn press(&mut self, name: &str) {
        let (id, node) = self.node(name);
        let revision = self.scene.revision;
        assert!(self.session.press(revision, id, node.generation, 1));
        self.apply();
    }

    fn pull(&mut self, name: &str) -> bool {
        let (id, node) = self.node(name);
        let kind = NativeEvent::Refresh as u32;
        let revision = self.scene.revision;
        let sent = self
            .session
            .native_event(revision, id, node.generation, kind, String::new(), 1);
        self.apply();
        sent
    }
}

#[test]
fn a_scroller_carries_what_it_hears_and_what_the_app_shows() {
    let plan = contract::compile(DECKS).unwrap();
    let session = Session::boot(
        &plan.encode(),
        1,
        DEFAULT_VIEWPORT,
        SafeAreaInsets::default(),
        FixedMeasure,
    )
    .unwrap();
    let mut page = Page {
        session,
        scene: wire::Mirror::default(),
    };
    page.apply();
    assert_eq!(page.flags("decks"), HEARS);
    assert_eq!(page.flags("shows"), SHOWS);

    assert!(page.pull("decks"));
    assert_eq!(page.flags("decks"), HEARS | SHOWS);
    assert_eq!(page.node("heard").1.text, "1");
    page.press("finish");
    assert_eq!(page.flags("decks"), HEARS);

    assert_ne!(page.node("disabled").1.flags & flag::DISABLED, 0);
    assert!(!page.pull("disabled"));
    assert_eq!(page.node("heard").1.text, "1");

    page.press("swap");
    assert_eq!(page.flags("plain"), 0);
    page.press("swap");
    assert_eq!(page.flags("decks"), HEARS);
    #[cfg(exact_dynamic_colours)]
    assert_eq!(page.node("decks").1.text_color, 0xFFAA_3300);
}

/// The second pull arrives before the first one's update reaches the canvas.
#[cfg(exact_list_reveals)]
#[test]
fn a_repeated_pull_refreshes_once_and_its_update_can_reveal() {
    let source = r##"component App:
  state loading = false
  state heard = 0
  action reload:
    loading = true
    heard = heard + 1
    scrollIntoView("last", block="end")
  view:
    column:
      scroll refresh=reload refreshing=loading height=200 testId="decks":
        column height=500 flex-shrink=0
        column id="last" height=20 flex-shrink=0 testId="last"
      text `${heard}` testId="heard"
"##;
    let plan = contract::compile(source).unwrap();
    let mut page = Page {
        session: Session::boot(
            &plan.encode(),
            1,
            DEFAULT_VIEWPORT,
            SafeAreaInsets::default(),
            FixedMeasure,
        )
        .unwrap(),
        scene: wire::Mirror::default(),
    };
    page.apply();
    let (id, node) = page.node("decks");
    let revision = page.scene.revision;
    let kind = NativeEvent::Refresh as u32;
    let sent = [1, 2].map(|now| {
        page.session
            .native_event(revision, id, node.generation, kind, String::new(), now)
    });
    assert_eq!(sent, [true, false]);
    let delta = page.session.take_and_acknowledge_delta().unwrap();
    page.scene.apply(&delta);
    assert_eq!(page.flags("decks"), HEARS | SHOWS);
    assert_eq!(page.node("heard").1.text, "1");
    let last = page.node("last").0;
    let revealed: Vec<u32> = page.scene.reveals.iter().map(|r| r[0]).collect();
    assert_eq!(revealed, [last]);
    assert!(page.session.take_and_acknowledge_delta().is_none());
}

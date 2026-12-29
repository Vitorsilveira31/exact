//! Which requests are for pictures, and when the host can free each (LLP 1162.003 D3).
use super::*;
use std::collections::BTreeSet;

const GRID: &str = r#"source thumb(id: string, token: string) -> Image:
  url "https://photos.example/{id}"
  header "Authorization" "Bearer {token}"

component App:
  state token = "ana"
  state page = 0
  derive shown = page < 20 && token != "" ? range(10).map(i => `${page * 10 + i}`) : []
  resource pictures = thumb(id, token) for id in shown
  derive there = shown.filter((id, i) => (pictures.at(i)?.width ?? 0) == 3).length
  action turn:
    page = page + 1
  action leave:
    token = ""
  view:
    column:
      text `${there} of page ${page}` testId="there"
      button "Next" press=turn testId="turn"
      button "Sign out" press=leave testId="leave"
"#;

struct App {
    session: Session,
    scene: wire::Mirror,
    /// The pictures that a host would keep.
    held: BTreeSet<u64>,
}

impl App {
    fn open() -> Self {
        let plan = contract::compile(GRID).unwrap().encode();
        let viewport = exact_engine_api::DEFAULT_VIEWPORT;
        let insets = SafeAreaInsets::default();
        let mut app = Self {
            session: Session::boot(&plan, 1, viewport, insets, FixedMeasure).unwrap(),
            scene: wire::Mirror::default(),
            held: BTreeSet::new(),
        };
        app.show();
        app
    }

    fn show(&mut self) {
        while let Some(delta) = self.session.take_and_acknowledge_delta() {
            self.scene.apply(&delta);
        }
        for id in self.session.take_aborted_http() {
            self.held.remove(&id);
        }
    }

    fn ask(&mut self) -> Vec<u64> {
        let requests = self.session.take_http_requests();
        for request in &requests {
            assert!(request.picture, "{request:?}");
            let token = ("Authorization".to_owned(), "Bearer ana".to_owned());
            assert!(request.headers.contains(&token), "{request:?}");
        }
        requests.iter().map(|request| request.id).collect()
    }

    fn answer(&mut self, id: u64) {
        self.held.insert(id);
        let body = format!(r#"{{"src":"picture:{id}","width":3,"height":2}}"#);
        let body = body.into_bytes();
        if !self.session.complete_http(id, 200, Vec::new(), body, 1) {
            self.held.remove(&id);
        }
        self.show();
    }

    fn there(&self) -> String {
        let id = self.scene.by_test_id("there").unwrap();
        self.scene.texts_under(id).concat()
    }

    fn press(&mut self, name: &str) {
        let id = self.scene.by_test_id(name).unwrap();
        let generation = self.scene.nodes[&id].generation;
        assert!(self.session.press(self.scene.revision, id, generation, 1));
        self.show();
    }
}

#[test]
fn two_hundred_pictures_are_released_as_their_rows_leave() {
    let mut app = App::open();
    for page in 0..20 {
        let ids = app.ask();
        assert_eq!(ids.len(), 10);
        ids.into_iter().for_each(|id| app.answer(id));
        assert_eq!(app.there(), format!("10 of page {page}"));
        assert_eq!(app.held.len(), 10, "page {page}");
        app.press("turn");
    }
    assert_eq!(app.held, BTreeSet::new());
}

#[test]
fn signing_out_releases_the_pictures_and_a_late_one() {
    let mut app = App::open();
    let ids = app.ask();
    let (late, there) = ids.split_first().unwrap();
    there.iter().for_each(|&id| app.answer(id));
    app.press("leave");
    assert_eq!(app.held, BTreeSet::new());
    app.answer(*late);
    assert_eq!(app.held, BTreeSet::new());
}

#[test]
fn a_reply_that_the_host_cannot_decode_fails_its_resource() {
    let mut app = App::open();
    let kind = exact_android::failure_kind_from_wire(3);
    assert_eq!(kind, exact_engine_api::FailureKind::Decode);
    for id in app.ask() {
        assert!(app.session.fail_http_with(id, kind, "no picture".into(), 1));
        app.show();
    }
    assert_eq!(app.there(), "0 of page 0");
    assert!(app.session.take_aborted_http().is_empty());
}

/// The activity keeps the pixels until `has_pending_revision` is false.
#[test]
fn a_picture_can_be_released_while_its_scene_waits_behind_another() {
    let mut app = App::open();
    let press = |app: &mut App, name: &str| {
        let id = app.scene.by_test_id(name).unwrap();
        let generation = app.scene.nodes[&id].generation;
        let revision = app.scene.revision;
        assert!(app.session.press(revision, id, generation, 1));
    };
    press(&mut app, "turn");
    assert!(app.session.take_delta().is_some());
    app.session.take_aborted_http();
    let next = app.session.take_http_requests()[0].id;
    let body = br#"{"src":"picture:0","width":3,"height":2}"#.to_vec();
    assert!(app.session.complete_http(next, 200, Vec::new(), body, 1));
    press(&mut app, "turn");
    assert!(app.session.take_delta().is_none());
    assert!(app.session.take_aborted_http().contains(&next));
    assert!(app.session.has_pending_revision());
    assert!(app.session.acknowledge_in_flight());
    assert!(app.session.take_delta().is_some());
}

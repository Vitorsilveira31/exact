//! The window's own copies of the pictures that a declared source answers (LLP 1162.003).
use super::*;
use crate::reads::pictures::tests::{serve, GRID};
use crate::reads::Reads;
use crate::Host;
use std::time::{Duration, Instant};

struct Window {
    host: Host<(), Reads>,
    http: Reads,
    cache: Cache,
    events: mpsc::Receiver<Action>,
    woken: mpsc::Receiver<()>,
}

impl Window {
    fn open(page: &str) -> Self {
        let plan = contract::compile(&page.replace("ORIGIN", &serve())).unwrap();
        let app = api::describe(std::path::Path::new("/"), &plan, false).unwrap();
        let http = Reads::open().unwrap();
        let links = api::desktop_links();
        let host = Host::boot_product(plan, "/", (), http.clone(), (360, 240), links).unwrap();
        let (wake, woken) = mpsc::channel();
        host.wake_with(Box::new(move || {
            let _ = wake.send(());
        }));
        let (send, events) = mpsc::channel();
        let cache = Cache::new(app.images, send);
        Self {
            host,
            http,
            cache,
            events,
            woken,
        }
    }

    /// One turn of the window. How many images it draws.
    fn turn(&mut self) -> usize {
        for event in self.events.try_iter() {
            let Action::Image(url, serial, image) = event else {
                panic!("expected a picture")
            };
            self.cache.finish(url, serial, image);
        }
        self.host.settle().unwrap();
        self.host.frame().unwrap();
        let rows = self.host.engine.image_and_vector_rows().unwrap().0;
        let scene = self.host.snapshot();
        let (photos, _) = self.cache.resolve(&self.http, scene, &rows, 16.);
        photos
            .values()
            .filter(|photo| photo.asset.is_some())
            .count()
    }

    fn until(&mut self, page: usize) {
        let there = format!("10 of page {page}");
        let deadline = Instant::now() + Duration::from_secs(20);
        while self.turn() != 10 || self.host.text("there").as_deref() != Some(&there) {
            assert!(Instant::now() < deadline, "{there}");
            // A picture arrives by either way, so neither wait can be long.
            let _ = self.woken.recv_timeout(Duration::from_millis(2));
        }
    }

    fn press(&mut self, name: &str) {
        let button = self.host.find(name).unwrap();
        self.host.press(button).unwrap();
    }

    /// The decoded pictures that the window keeps.
    fn kept(&self) -> usize {
        let ours = |url: &&String| url.starts_with(api::SOURCE_PICTURE);
        self.cache.current.keys().filter(ours).count()
    }
}

#[test]
fn a_window_draws_two_hundred_thumbnails_and_keeps_none() {
    let mut window = Window::open(GRID);
    for page in 0..20 {
        window.until(page);
        assert_eq!(window.kept(), 10, "page {page}");
        window.press("turn");
    }
    assert_eq!(window.turn(), 0);
    assert_eq!((window.kept(), window.host.pictures_held()), (0, 0));
}

/// The image stays in the page here, so only the released picture can empty it.
#[test]
fn an_image_does_not_outlive_the_picture_that_its_resource_let_go() {
    let source = GRID.replace(
        "for id, i in shown key=id:\n        image (pictures.at(i)?.src ?? \"\") alt=id",
        "for i in range(10) key=i:\n        image (pictures.at(i)?.src ?? \"\") alt=\"\"",
    );
    assert_ne!(source, GRID);
    let mut window = Window::open(&source);
    window.until(0);
    window.press("leave");
    assert_eq!(window.turn(), 0);
    assert_eq!((window.kept(), window.host.pictures_held()), (0, 0));
}

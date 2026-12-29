//! Pictures an app names by URL, against a server that counts requests (LLP 1197 D1).
#![cfg(feature = "web-pictures")]

use exact_windows::{Display, Frame, Input, Program};
use std::io::{BufRead, BufReader, Write};
use std::net::TcpListener;
use std::sync::mpsc::{self, Receiver, Sender};
use std::time::Duration;

const ALBUM: &str = r#"component App:
  state open = true
  action toggle:
    open = !open
  view:
    column:
      if open:
        image "URL" width=20 height=20 aria-label="Cover"
      button "Cover" press=toggle testId="toggle" height=32
"#;
const RED: [u8; 4] = [0xd0, 0x20, 0x10, 0xff];

/// Answer each request with `body` after a word on `go`, and report its path.
fn serve(body: Vec<u8>) -> (String, Sender<()>, Receiver<String>) {
    let listener = TcpListener::bind("127.0.0.1:0").unwrap();
    let origin = format!("http://{}", listener.local_addr().unwrap());
    let ((asked, paths), (go, ready)) = (mpsc::channel(), mpsc::channel());
    std::thread::spawn(move || {
        for peer in listener.incoming() {
            let mut peer = peer.unwrap();
            let line = BufReader::new(&peer).lines().next().unwrap().unwrap();
            let path = line.split(' ').nth(1).unwrap().to_owned();
            if asked.send(path).is_err() || ready.recv().is_err() {
                return;
            }
            let head = "HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length:";
            let _ = write!(peer, "{head} {}\r\n\r\n", body.len());
            let _ = peer.write_all(&body);
        }
    });
    (origin, go, paths)
}

fn still() -> Vec<u8> {
    let mut bytes = Vec::new();
    let pixels = RED.repeat(16);
    image::codecs::webp::WebPEncoder::new_lossless(&mut bytes)
        .encode(&pixels, 4, 4, image::ExtendedColorType::Rgba8)
        .unwrap();
    bytes
}

struct Window(Display, Receiver<()>);

impl Window {
    fn open(url: &str) -> Self {
        Self::load(&ALBUM.replace("URL", url))
    }

    fn load(source: &str) -> Self {
        let plan = contract::compile(source).unwrap();
        let program = Program::preview(&plan.encode(), "/").unwrap();
        let (wake, woken) = mpsc::channel();
        let display = Display::open(&program, (100, 80), 96, move || {
            let _ = wake.send(());
        });
        let mut window = Self(display.unwrap(), woken);
        window.show(Input::Expose);
        window
    }

    fn show(&mut self, input: Input) {
        self.0.dispatch(input, |frame, _| Ok(frame)).unwrap();
    }

    fn toggle(&mut self) {
        let node = self.0.host.find("toggle").unwrap();
        self.0.host.press(node).unwrap();
        self.show(Input::Tick);
    }

    fn woken(&mut self) {
        self.1
            .recv_timeout(Duration::from_secs(10))
            .expect("the picture did not wake the window");
        self.show(Input::Tick);
    }

    fn red(&self) -> bool {
        let Frame { width, pixels, .. } = &self.0.host.presented().unwrap().frame;
        pixels[*width as usize * 10 + 10] == 0xffd02010
    }
}

#[test]
fn seeded_a_picture_wakes_the_window_and_returns_without_another_request() {
    let (origin, go, paths) = serve(still());
    let mut window = Window::open(&format!("{origin}/cover"));
    assert_eq!(
        paths.recv_timeout(Duration::from_secs(10)).unwrap(),
        "/cover"
    );
    // One request serves every turn until the reply.
    window.show(Input::Tick);
    window.show(Input::Tick);
    assert!(!window.red());
    go.send(()).unwrap();
    window.woken();
    assert!(window.red());

    window.toggle();
    assert!(!window.red());
    window.toggle();
    assert!(window.red());
    assert!(
        paths.try_recv().is_err(),
        "the kept picture was requested again"
    );
}

#[test]
fn seeded_a_broken_picture_leaves_the_page_and_is_not_requested_every_turn() {
    let (origin, go, paths) = serve(b"not a picture".to_vec());
    let mut window = Window::open(&format!("{origin}/broken"));
    paths.recv_timeout(Duration::from_secs(10)).unwrap();
    go.send(()).unwrap();
    window.woken();
    window.show(Input::Tick);
    assert!(!window.red());
    assert!(window.0.host.find("toggle").is_some());
    assert!(paths.try_recv().is_err());
}

#[test]
fn seeded_a_picture_no_request_can_reach_is_refused_before_the_window_opens() {
    let refused = |source: &str| {
        let plan = contract::compile(&ALBUM.replace("URL", source)).unwrap();
        Program::admit(plan, "/").err()
    };
    for source in ["cover.png", "http://feed.example/cover"] {
        assert!(refused(source).unwrap().contains(source));
    }
    assert_eq!(refused("https://feed.example/cover"), None);
}

/// A source from data is known only once it arrives.
#[test]
fn seeded_plain_http_from_data_is_never_requested() {
    let (origin, _go, paths) = serve(still());
    let url = origin.replace("127.0.0.1", "localhost");
    let source = ALBUM.replace("state open = true", &format!("state open = true\n  state url = \"{url}\"\n  action swap(value: string):\n    url = value"));
    let source = source.replace("image \"URL\"", "image url");
    let mut window = Window::load(&source);
    window.show(Input::Tick);
    assert!(paths.recv_timeout(Duration::from_millis(300)).is_err());
    assert!(!window.red());
}

const GRID: &str = r#"source thumb(id: string, token: string) -> Image:
  url "ORIGIN/{id}"
  header "Authorization" "Bearer {token}"

component App:
  state token = "ana"
  state page = 0
  derive shown = page < 20 && token != "" ? range(10).map(i => `${page * 10 + i}`) : []
  resource pictures = thumb(id, token) for id in shown
  derive there = shown.filter((id, i) => (pictures.at(i)?.width ?? 0) == 4).length
  action turn:
    page = page + 1
  action leave:
    token = ""
  view:
    column:
      row:
        for id, i in shown key=id:
          image (pictures.at(i)?.src ?? "") aria-label=id width=20 height=20
      text `${there} of page ${page}` testId="there"
      button "Next" press=turn testId="turn" height=8
      button "Sign out" press=leave testId="leave" height=8
"#;

impl Window {
    /// Step the window until each picture of its page is drawn.
    fn page(&mut self, page: usize) {
        let there = format!("10 of page {page}");
        while self.0.host.text("there").as_deref() != Some(&there) || self.drawn() < 5 {
            self.woken();
        }
    }

    /// How many of the five pictures inside the window show.
    fn drawn(&self) -> usize {
        let Frame { width, pixels, .. } = &self.0.host.presented().unwrap().frame;
        let row = *width as usize * 10;
        let shown = |i: &usize| pixels[row + i * 20 + 10] == 0xffd02010;
        (0..5).filter(shown).count()
    }

    fn press(&mut self, name: &str) {
        let node = self.0.host.find(name).unwrap();
        self.0.host.press(node).unwrap();
        self.show(Input::Tick);
    }

    fn held(&self) -> usize {
        self.0.host.pictures_held()
    }
}

/// LLP 1162.003 D3.
#[test]
fn two_hundred_pictures_of_a_source_show_and_are_freed() {
    let (origin, go, _paths) = serve(still());
    (0..200).for_each(|_| go.send(()).unwrap());
    let mut window = Window::load(&GRID.replace("ORIGIN", &origin));
    for page in 0..20 {
        window.page(page);
        assert_eq!(window.held(), 10, "page {page}");
        window.press("turn");
    }
    assert_eq!((window.held(), window.drawn()), (0, 0));
}

#[test]
fn signing_out_takes_the_pictures_of_a_source_away() {
    let (origin, go, _paths) = serve(still());
    (0..10).for_each(|_| go.send(()).unwrap());
    let mut window = Window::load(&GRID.replace("ORIGIN", &origin));
    window.page(0);
    window.press("leave");
    assert_eq!((window.held(), window.drawn()), (0, 0));
}

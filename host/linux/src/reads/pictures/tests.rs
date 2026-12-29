use crate::reads::Reads;
use crate::Host;
use std::io::{BufRead, BufReader, Write};
use std::net::TcpListener;
use std::sync::mpsc::{self, Receiver};
use std::time::{Duration, Instant};

const WAIT: Duration = Duration::from_secs(20);
pub(crate) const GRID: &str = r#"source thumb(id: string, token: string) -> Image:
  url "ORIGIN/{id}"
  header "Authorization" "Bearer {token}"

component App:
  state token = "ana"
  state page = 0
  derive shown = page < 20 && token != "" ? range(10).map(i => `ok-${page * 10 + i}`) : []
  resource pictures = thumb(id, token) for id in shown
  derive there = shown.filter((id, i) => (pictures.at(i)?.width ?? 0) == 3).length
  action turn:
    page = page + 1
  action leave:
    token = ""
  view:
    column:
      text `${there} of page ${page}` testId="there"
      for id, i in shown key=id:
        image (pictures.at(i)?.src ?? "") alt=id width=8 height=8
      button "Next" press=turn testId="turn"
      button "Sign out" press=leave testId="leave"
"#;

const ONE: &str = r#"source thumb(id: string, token: string) -> Image:
  url "ORIGIN/{id}"
  header "Authorization" "Bearer {token}"

component App:
  resource picture = thumb("PATH", "TOKEN")
  view:
    column:
      text (match failure(picture) { case some(f) => f.code, case none => `${picture.width}` }) testId="end"
"#;

fn webp() -> Vec<u8> {
    let mut file = Vec::new();
    image::codecs::webp::WebPEncoder::new_lossless(&mut file)
        .encode(&[208; 24], 3, 2, image::ExtendedColorType::Rgba8)
        .unwrap();
    file
}

/// A PNG of 3 by 2 whose frame is whole and whose pixels are not.
fn damaged() -> Vec<u8> {
    let mut file = Vec::new();
    let mut encoder = png::Encoder::new(&mut file, 3, 2);
    encoder.set_color(png::ColorType::Rgba);
    let mut writer = encoder.write_header().unwrap();
    writer.write_image_data(&[208; 24]).unwrap();
    writer.finish().unwrap();
    let pixels = file.windows(4).position(|name| name == b"IDAT").unwrap() + 4;
    file[pixels..pixels + 8].fill(0);
    file
}

/// The boxes of a HEIC of 3 by 2, without its pixels.
const HEIC: &[u8] = b"\0\0\0\x10ftypheic\0\0\0\0\
    \0\0\0\x1cmeta\0\0\0\x14ispe\0\0\0\0\0\0\0\x03\0\0\0\x02";

/// A server of pictures for the bearer of `ana`.
pub(crate) fn serve() -> String {
    let server = TcpListener::bind("127.0.0.1:0").unwrap();
    let origin = format!("http://{}", server.local_addr().unwrap());
    std::thread::spawn(move || {
        for peer in server.incoming().map_while(Result::ok) {
            std::thread::spawn(move || {
                let mut lines = BufReader::new(&peer).lines().map_while(Result::ok);
                let first = lines.next().unwrap_or_default();
                let head: Vec<_> = lines.take_while(|line| !line.is_empty()).collect();
                let signed = head
                    .iter()
                    .any(|line| line.eq_ignore_ascii_case("authorization: bearer ana"));
                let path = first.split(' ').nth(1).unwrap_or_default();
                let (status, body) = match path {
                    _ if !signed && path != "/public" => ("401 Unauthorized", b"{}".to_vec()),
                    "/svg" => (
                        "200 OK",
                        br#"<svg xmlns="http://www.w3.org/2000/svg" width="3" height="2"/>"#
                            .to_vec(),
                    ),
                    "/html" => ("200 OK", b"<!doctype html><p>Sign in".to_vec()),
                    "/cut" => ("200 OK", webp()[..40].to_vec()),
                    "/damaged" => ("200 OK", damaged()),
                    "/heic" => ("200 OK", HEIC.to_vec()),
                    "/large-heic" => ("200 OK", [HEIC, &vec![0; 8 << 20]].concat()),
                    "/moved" => ("302 Found\r\nLocation: /public", Vec::new()),
                    "/most" => ("200 OK", padded(super::MOST)),
                    "/more" => ("200 OK", padded(super::MOST + 2)),
                    _ => ("200 OK", webp()),
                };
                let length = body.len();
                let mut peer = &peer;
                let _ = write!(
                    peer,
                    "HTTP/1.1 {status}\r\nConnection: close\r\nContent-Length: {length}\r\n\r\n"
                );
                let _ = peer.write_all(&body);
            });
        }
    });
    origin
}

/// A picture of exactly `length` bytes. A reader skips the chunk that fills it.
fn padded(length: usize) -> Vec<u8> {
    let mut file = webp();
    let filling = length - file.len() - 8;
    file.extend(b"NONE");
    file.extend((filling as u32).to_le_bytes());
    file.resize(length, 0);
    file[4..8].copy_from_slice(&(length as u32 - 8).to_le_bytes());
    file
}

struct Window(Host<(), Reads>, Receiver<()>);

impl Window {
    fn open(source: &str) -> Self {
        Self::reading(source, Reads::open().unwrap())
    }

    fn reading(source: &str, http: Reads) -> Self {
        let plan = contract::compile(source).unwrap();
        let mut host = Host::boot(plan, "/", (), http, (256, 144)).unwrap();
        let (wake, woken) = mpsc::channel();
        host.wake_with(Box::new(move || {
            let _ = wake.send(());
        }));
        host.settle().unwrap();
        host.frame().unwrap();
        Self(host, woken)
    }

    fn until(&mut self, what: &str, done: impl Fn(&Host<(), Reads>) -> bool) {
        let deadline = Instant::now() + WAIT;
        while !done(&self.0) {
            let left = deadline.saturating_duration_since(Instant::now());
            (self.1.recv_timeout(left)).unwrap_or_else(|_| {
                panic!("{what}: {:?}, {} held", self.0.text("there"), self.held())
            });
            self.0.settle().unwrap();
            self.0.frame().unwrap();
        }
    }

    fn press(&mut self, name: &str) {
        let button = self.0.find(name).unwrap();
        self.0.press(button).unwrap();
        self.0.settle().unwrap();
        self.0.frame().unwrap();
    }

    fn held(&self) -> usize {
        self.0.pictures_held()
    }
}

#[test]
fn two_hundred_thumbnails_come_and_go() {
    let mut window = Window::open(&GRID.replace("ORIGIN", &serve()));
    for page in 0..20 {
        let there = format!("10 of page {page}");
        window.until(&there, |host| host.text("there").as_deref() == Some(&there));
        assert_eq!(window.held(), 10, "page {page}");
        window.press("turn");
    }
    assert_eq!(window.held(), 0);
}

#[test]
fn signing_out_frees_the_pictures() {
    let mut window = Window::open(&GRID.replace("ORIGIN", &serve()));
    window.until("the first page", |host| {
        host.text("there").as_deref() == Some("10 of page 0")
    });
    window.press("leave");
    assert_eq!(window.held(), 0);
}

#[test]
fn a_reply_that_is_no_picture_fails_its_resource() {
    let origin = serve();
    let ends = |path: &str, token: &str, end: &str| {
        let source = ONE.replace("ORIGIN", &origin);
        let mut window = Window::open(&source.replace("PATH", path).replace("TOKEN", token));
        window.until(path, |host| {
            host.text("end").is_some_and(|text| text != "0")
        });
        assert_eq!(window.0.text("end").as_deref(), Some(end), "{path}");
        assert_eq!(window.held(), usize::from(end == "3"), "{path}");
    };
    ends("ok", "ana", "3");
    ends("most", "ana", "3");
    ends("more", "ana", "refused");
    for path in ["svg", "html", "cut", "damaged", "heic", "moved"] {
        ends(path, "ana", "error");
    }
    ends("ok", "bo", "error");
}

#[test]
fn the_codec_of_the_computer_reads_a_heic_of_at_most_8_mib() {
    for (path, end, held) in [("heic", "2", 1), ("large-heic", "error", 0)] {
        let http = Reads::open().unwrap();
        (http.pictures).decode_with(Box::new(|_| Ok((2, 3))));
        let source = ONE.replace("ORIGIN", &serve()).replace("PATH", path);
        let mut window = Window::reading(&source.replace("TOKEN", "ana"), http);
        window.until(path, |host| host.text("end").as_deref() == Some(end));
        assert_eq!(window.held(), held, "{path}");
    }
}

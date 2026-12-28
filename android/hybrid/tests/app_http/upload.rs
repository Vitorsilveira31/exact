//! `exactBodyFrom` reads the part from the app file that the host finds, while it sends it.
use super::*;
use std::path::PathBuf;

const CONTRACT: &str = r#"
component App:
  resource preview = save("https://127.0.0.1:4433/clip?0-5") as shape string else empty()
  mutation saved as shape string
  action persist(range: string):
    send saved = save(`https://127.0.0.1:4433/clip?${range}`)
  view:
    column:
      text `Preview ${preview}`
      text `Saved ${saved ?? "nothing"}`
      button press=persist("3-5242883") testId="inner":
        text "Inner"
      button press=persist("5242880-") testId="rest":
        text "Rest"
      button press=persist("0-5243881") testId="past":
        text "Past"
"#;

const SOURCE: &str = r#"import { fetch } from "exact:http";
function save(url) {
    const [start, end] = url.split("?")[1].split("-").map((at) => at ? Number(at) : undefined);
    const exactBodyFrom = { path: "app:/tmp/clip", start, end };
    try { return "answered " + fetch(url, { method: "PUT", exactBodyFrom }).status; }
    catch (e) { return "refused: " + (e.reason || e.message); }
}
export { save };"#;

struct Clip(PathBuf, Vec<u8>);

impl Clip {
    fn new(name: &str, size: usize) -> Self {
        let name = format!("exact-app-http-{}-{name}", std::process::id());
        let path = std::env::temp_dir().join(name);
        let bytes: Vec<u8> = (0..size as u32)
            .map(|at| (at * 7 + at / 251) as u8)
            .collect();
        std::fs::write(&path, &bytes).unwrap();
        Self(path, bytes)
    }
}

impl Drop for Clip {
    fn drop(&mut self) {
        let _ = std::fs::remove_file(&self.0);
    }
}

/// An app whose client finds `clip` and takes the other steps from `answer`.
fn sending(clip: &Clip, answer: impl Fn(Step) -> Option<Vec<u8>> + Send + Sync + 'static) -> App {
    let plan = contract::compile(CONTRACT).unwrap();
    let found = clip.0.to_str().unwrap().as_bytes().to_vec();
    let answer = move |step, data: &[u8]| match step {
        Step::File => (data == b"app:/tmp/clip").then(|| found.clone()),
        _ => answer(step),
    };
    boot(
        &plan,
        SOURCE,
        &["save"],
        &["fs.read app:/tmp"],
        Box::new(answer),
    )
}

fn head(fields: &[(&str, &str)]) -> Option<Vec<u8>> {
    let fields = fields.iter().map(|(n, v)| (n.to_string(), v.to_string()));
    Some(encode_http_headers(&fields.collect::<Vec<_>>()).unwrap())
}

impl App {
    /// What the page shows after a press sent the part to its end.
    fn send(&mut self, id: &str) -> String {
        self.press(id);
        self.answered().remove(1)
    }

    /// The body of the next request, after its `Open` with the length of the part.
    fn body(&self, length: u64) -> Vec<u8> {
        let (step, _, frame) = self.step();
        assert_eq!((step, &frame[..8]), (Step::Open, &length.to_be_bytes()[..]));
        let mut body = Vec::new();
        loop {
            match self.step() {
                (Step::Write, _, part) => {
                    assert!(part.len() <= 64 * 1024, "{} bytes at once", part.len());
                    body.extend(part);
                }
                (step, ..) => {
                    assert_eq!(step, Step::Head);
                    return body;
                }
            }
        }
    }

    fn skip(&self, steps: &[Step]) {
        for step in steps {
            assert_eq!(self.step().0, *step);
        }
    }
}

const MIB: usize = 1024 * 1024;

#[test]
fn every_request_sends_the_part_from_its_start() {
    let clip = Clip::new("part", 5 * MIB + 1000);
    let answers = [
        head(&[(":status", "200")]),
        head(&[(":status", "503")]),
        head(&[(":status", "200")]),
        head(&[(":status", "307"), ("location", "/moved")]),
    ];
    let answers = Mutex::new(answers.to_vec());
    let mut app = sending(&clip, move |step| match step {
        Step::Head => answers.lock().unwrap().pop().unwrap(),
        _ => Some(Vec::new()),
    });
    let shown = app.mirror.texts_under(app.mirror.roots[0]);
    assert!(shown[0].contains("refused: outside_grant"), "{shown:?}");
    assert!(app.steps.try_recv().is_err(), "a resource opened the file");

    let inner = &clip.1[3..5 * MIB + 3];
    assert_eq!(app.send("inner"), "Saved answered 200");
    app.skip(&[Step::File]);
    for _ in 0..2 {
        assert!(app.body(inner.len() as u64) == inner);
        app.skip(&[Step::Read, Step::Close]);
    }
    assert_eq!(app.send("inner"), "Saved answered 503");
    app.skip(&[Step::File]);
    assert!(app.body(inner.len() as u64) == inner);
    app.skip(&[Step::Read, Step::Close]);
    assert_eq!(app.send("rest"), "Saved answered 200");
    app.skip(&[Step::File]);
    assert!(app.body(1000) == clip.1[5 * MIB..]);
    app.skip(&[Step::Read, Step::Close]);

    let shown = app.send("past");
    assert!(
        shown.contains("refused:") && shown.contains("5243880"),
        "{shown}"
    );
    app.skip(&[Step::File]);
    std::fs::remove_file(&clip.0).unwrap();
    let missing = app.send("rest");
    assert!(missing.starts_with("Saved refused:"), "{missing}");
    app.skip(&[Step::File]);
    assert!(
        app.steps.try_recv().is_err(),
        "a refused part made a request"
    );
}

#[test]
fn a_file_cut_short_fails_the_request() {
    let clip = Clip::new("short", 5 * MIB + 1000);
    let path = clip.0.clone();
    let mut app = sending(&clip, move |step| {
        if step == Step::Write {
            let file = std::fs::OpenOptions::new().write(true).open(&path);
            file.unwrap().set_len(MIB as u64).unwrap();
        }
        Some(Vec::new())
    });
    let shown = app.send("inner");
    assert!(shown.contains("ended before its part"), "{shown}");
    let steps: Vec<Step> = app.steps.try_iter().map(|(step, ..)| step).collect();
    assert_eq!(steps.last(), Some(&Step::Close));
    assert!(
        !steps.contains(&Step::Head),
        "a short body ended the request"
    );
}

#[test]
fn a_failed_request_stops_reading_the_file() {
    let clip = Clip::new("failed", 5 * MIB + 1000);
    let mut app = sending(&clip, |step| match step {
        Step::Head => head(&[(":error", "Connection reset")]),
        _ => None,
    });
    let shown = app.send("inner");
    assert!(shown.contains("Connection reset"), "{shown}");
    app.skip(&[Step::File, Step::Open, Step::Write, Step::Head, Step::Close]);
}

/// Progress counts from the start of the part, and leaves out the piece that failed.
#[test]
fn progress_counts_the_bytes_that_were_written() {
    use exact_android::app_http::upload::send;
    use exact_core_engine::ibex_carrier::upload::{FilePart, Progress};
    use std::cell::RefCell;

    const PIECE: usize = 64 * 1024;
    let clip = Clip::new("progress", 3 * PIECE);
    let (start, len) = (1000, PIECE + 500);
    let total = len as u64;
    for (accepted, counts, sent) in [
        (2, vec![0, PIECE as u64], total),
        (1, vec![0, PIECE as u64], PIECE as u64),
        (0, vec![0], 0),
    ] {
        let part = FilePart {
            file: std::fs::File::open(&clip.0).unwrap(),
            start: start as u64,
            len: total,
            progress: Arc::new(Progress::default()),
        };
        part.progress.begin(total);
        // What was counted before each write, and the bytes that it got.
        let writes = RefCell::new((Vec::new(), Vec::new()));
        send(&part, |piece| {
            let (before, body) = &mut *writes.borrow_mut();
            before.push(part.progress.read().unwrap().0);
            body.extend_from_slice(piece);
            before.len() <= accepted
        })
        .unwrap();
        let (before, body) = writes.into_inner();
        assert_eq!(before, counts, "{accepted} accepted");
        assert!(body == clip.1[start..start + body.len()]);
        assert_eq!(part.progress.read(), Some((sent, total)));
    }
}

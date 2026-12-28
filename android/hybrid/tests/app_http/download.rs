//! `exactBodyTo` writes a reply to an app file while the host's client reads it.
use super::*;
use std::path::PathBuf;

const CONTRACT: &str = r#"
component App:
  mutation saved as shape string
  action persist(path: string):
    send saved = save(path)
  view:
    column:
      text `Saved ${saved ?? "nothing"}`
      button press=persist("app:/data/clips/new/one") testId="one":
        text "One"
      button press=persist("app:/data/private") testId="private":
        text "Private"
"#;

const SOURCE: &str = r#"import { fetch } from "exact:http";
function save(path) {
    try {
        const { status, body, exactBodyTo } = fetch("https://127.0.0.1:4433/clip", { exactBodyTo: path });
        return `${status} ${body.byteLength} ${exactBodyTo?.path} ${exactBodyTo?.bytes}`;
    } catch (e) { return "refused: " + (e.reason || e.message); }
}
export { save };"#;

/// The bytes of one `Read`.
const PART: usize = 64 * 1024;
const PARTS: usize = 192;

struct Folder(PathBuf);

impl Folder {
    fn new(name: &str) -> Self {
        let name = format!("exact-app-http-{}-{name}", std::process::id());
        let path = std::env::temp_dir().join(name);
        let _ = std::fs::remove_dir_all(&path);
        Self(path)
    }

    /// Every file below `app:/data/clips/`, with its size.
    fn clips(&self) -> Vec<(String, u64)> {
        let folder = std::fs::read_dir(self.0.join("clips/new")).unwrap();
        let entries = folder.map(|entry| entry.unwrap());
        entries
            .map(|entry| {
                let size = entry.metadata().unwrap().len();
                (entry.file_name().into_string().unwrap(), size)
            })
            .collect()
    }
}

impl Drop for Folder {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.0);
    }
}

/// An app that keeps its files in `folder` and takes the other steps from `answer`.
fn saving(
    folder: &Folder,
    answer: impl Fn(Step) -> Option<Vec<u8>> + Send + Sync + 'static,
) -> App {
    let plan = contract::compile(CONTRACT).unwrap();
    let data = folder.0.to_str().unwrap().as_bytes().to_vec();
    let answer = move |step, _: &[u8]| match step {
        Step::Data => Some(data.clone()),
        _ => answer(step),
    };
    let grants = ["fs.write app:/data/clips"];
    boot(&plan, SOURCE, &["save"], &grants, Box::new(answer))
}

fn head(status: &str) -> Option<Vec<u8>> {
    Some(encode_http_headers(&[(":status".into(), status.into())]).unwrap())
}

fn part(number: usize) -> Vec<u8> {
    vec![number as u8; PART]
}

#[test]
fn a_whole_2xx_reply_replaces_the_file() {
    let folder = Folder::new("whole");
    // The status of each reply, the parts of its body, and whether the client then loses it.
    let replies = Mutex::new(vec![
        ("200", 3, true),
        ("404", 1, false),
        ("200", PARTS, false),
    ]);
    let sent = Mutex::new(0);
    let mut app = saving(&folder, move |step| {
        let mut replies = replies.lock().unwrap();
        let mut sent = sent.lock().unwrap();
        let &(status, parts, lost) = replies.last().unwrap();
        if step == Step::Head {
            *sent = 0;
            return head(status);
        }
        assert_eq!(step, Step::Read);
        *sent += 1;
        if *sent <= parts {
            return Some(part(*sent));
        }
        replies.pop();
        (!lost).then(Vec::new)
    });
    let mut save = || {
        app.press("one");
        app.answered().remove(0)
    };
    let size = PARTS * PART;
    let holds = || {
        assert_eq!(folder.clips(), [("one".into(), size as u64)]);
        let file = std::fs::read(folder.0.join("clips/new/one")).unwrap();
        assert!((file.chunks(PART).zip(1..)).all(|(bytes, number)| bytes == part(number)));
    };
    let saved = format!("Saved 200 0 app:/data/clips/new/one {size}");
    assert_eq!(save(), saved);
    holds();
    assert_eq!(save(), format!("Saved 404 {PART} undefined undefined"));
    holds();
    let lost = save();
    assert!(lost.contains("HTTP response interrupted"), "{lost}");
    holds();

    let steps: Vec<Step> = app.steps.try_iter().map(|(step, ..)| step).collect();
    let count = |of| steps.iter().filter(|step| **step == of).count();
    assert_eq!([Step::Data, Step::Open, Step::Close].map(count), [3; 3]);
    app.press("private");
    let refused = app.answered().remove(0);
    assert_eq!(refused, "Saved refused: outside_grant");
    assert!(app.steps.try_recv().is_err(), "a refused path made a step");
}

#[test]
fn closing_the_session_removes_the_part_that_arrived() {
    let folder = Folder::new("closed");
    let (closed, wait) = mpsc::channel::<()>();
    let wait = Mutex::new(wait);
    let started = Mutex::new(false);
    let mut app = saving(&folder, move |step| {
        if step == Step::Head {
            return head("200");
        }
        if !std::mem::replace(&mut *started.lock().unwrap(), true) {
            return Some(part(1));
        }
        // Ends when the test lets go of the other end.
        let _ = wait.lock().unwrap().recv();
        None
    });
    app.press("one");
    let steps = [(); 5].map(|_| app.step().0);
    let expected = [Step::Data, Step::Open, Step::Head, Step::Read, Step::Read];
    assert_eq!(steps, expected);
    let [(name, size)] = &folder.clips()[..] else {
        panic!("{:?}", folder.clips())
    };
    assert!(name.ends_with(".partial"), "{name}");
    assert_eq!(*size, PART as u64);
    drop(app.session);
    let step = app.steps.recv_timeout(Duration::from_secs(20)).unwrap().0;
    assert_eq!(step, Step::Close);
    drop(closed);
    let end = std::time::Instant::now() + Duration::from_secs(20);
    while !folder.clips().is_empty() {
        assert!(std::time::Instant::now() < end, "{:?}", folder.clips());
        std::thread::sleep(Duration::from_millis(5));
    }
}

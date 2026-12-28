//! The Swift hop of a saved reply against a server in this process. The caller owns the one
//! sender library, whose app keeps its files in `home`.
use crate::url_session::tests::{accept, read_head};
use crate::url_session::{upload::tests::footprint, HttpCalls, Sender};
use exact_js_ibex::capsec_carriers::{CarrierError, ExactHttpCarrier};
use exact_js_ibex::download::Download;
use std::io::{Read, Write};
use std::net::{Ipv4Addr, Shutdown, TcpListener, TcpStream};
use std::path::{Path, PathBuf};
use std::sync::Arc;

const MIB: usize = 1 << 20;
const NAME: &str = "app:/data/clips/new/one";

pub(in crate::url_session) fn a_reply_replaces_the_file_once_it_is_whole(
    sender: &Sender<()>,
    owner: &HttpCalls<()>,
    home: &Path,
) {
    let folder = home.join("Library/Application Support/data");
    let clip = folder.join("clips/new/one");
    let bytes: Vec<u8> = (0..12 * MIB).map(|i| (i * 31 / 7) as u8).collect();
    let saved = save(sender, NAME, |socket| {
        head(socket, "200 OK", bytes.len());
        socket.write_all(&bytes[..MIB]).unwrap();
        assert!(!clip.exists(), "the file is there before its last byte");
        socket.write_all(&bytes[MIB..]).unwrap();
    });
    assert_eq!(saved, Ok((200, Some(bytes.len() as u64))));
    let holds = |what: &str| {
        assert!(std::fs::read(&clip).unwrap() == bytes, "{what}");
        assert_eq!(files(&folder), [clip.clone()], "{what}");
    };
    holds("the whole reply");

    let missing = save(sender, NAME, |socket| {
        head(socket, "404 Not Found", 4);
        socket.write_all(b"none").unwrap();
    });
    assert_eq!(missing, Ok((404, None)));
    holds("a 404");
    // The server closes the connection before the length it gave.
    let cut = save(sender, NAME, |socket| {
        head(socket, "200 OK", bytes.len());
        socket.write_all(&bytes[..MIB]).unwrap();
        socket.shutdown(Shutdown::Both).unwrap();
    });
    assert!(matches!(cut, Err(CarrierError::Transport(_))), "{cut:?}");
    holds("a lost connection");
    // The app closes, or a newer call takes the place of this one.
    let cancelled = save(sender, NAME, |socket| {
        head(socket, "200 OK", bytes.len());
        socket.write_all(&bytes[..MIB]).unwrap();
        owner.finish(std::iter::once(0));
        assert!(matches!(socket.read(&mut [0]), Ok(0) | Err(_)));
    });
    assert!(cancelled.is_err(), "{cancelled:?}");
    holds("a cancelled call");
    owner.issue(0, ());

    let before = footprint();
    let mut peak = before;
    let large = save(sender, "app:/data/large", |socket| {
        head(socket, "200 OK", 128 * MIB);
        for _ in 0..128 {
            socket.write_all(&bytes[..MIB]).unwrap();
            peak = peak.max(footprint());
        }
    });
    assert_eq!(large, Ok((200, Some(128 * MIB as u64))));
    let grown = peak - before;
    eprintln!("a 128 MiB download took {} KiB of memory", grown / 1024);
    // The system reads ahead by some parts of 4 MiB, however large the body is.
    assert!(grown < 64 * MIB as u64, "{grown} bytes for the download");
}

/// Ask for `path` while `server` answers. The answer is the status and the bytes written.
fn save(
    sender: &Sender<()>,
    path: &str,
    server: impl FnOnce(&mut TcpStream),
) -> Result<(u16, Option<u64>), CarrierError> {
    let listener = TcpListener::bind((Ipv4Addr::LOCALHOST, 0)).unwrap();
    let origin = format!("http://{}", listener.local_addr().unwrap());
    let grants = format!("net.fetch {origin}\nfs.write app:/data");
    let mut policy = exact_grants::policy::AppGrantPolicy::empty();
    policy.app = exact_grants::GrantSet::parse(&grants).unwrap();
    let policy = Arc::new(policy.resolve(&Default::default()).unwrap());
    let session = exact_js_ibex::CapSecSession::new(policy);
    let carrier = ExactHttpCarrier::new(session, Arc::new(sender.clone()));
    let to = Some(Download::new(path)?);
    std::thread::scope(|scope| {
        let asked = scope.spawn(move || {
            let answer =
                carrier.fetch_to("app", &origin, "GET", vec![], Vec::new().into(), MIB, to)?;
            Ok((answer.0.status, answer.1.map(|file| file.bytes)))
        });
        let mut socket = accept(&listener);
        read_head(&mut socket);
        server(&mut socket);
        asked.join().unwrap()
    })
}

fn head(socket: &mut TcpStream, status: &str, length: usize) {
    write!(
        socket,
        "HTTP/1.1 {status}\r\nContent-Length: {length}\r\n\r\n"
    )
    .unwrap();
}

/// Every file below `folder`.
fn files(folder: &Path) -> Vec<PathBuf> {
    let mut found = Vec::new();
    for entry in std::fs::read_dir(folder).unwrap() {
        let path = entry.unwrap().path();
        match path.is_dir() {
            true => found.extend(files(&path)),
            false => found.push(path),
        }
    }
    found
}

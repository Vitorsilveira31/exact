//! The Swift upload hop against servers in this process. The caller owns the one sender library.
use super::*;
use crate::url_session::tests::{accept, request};
use crate::url_session::{HttpCalls, Sender};
use exact_grants::AppFilePart;
use exact_js_ibex::capsec_carriers::{CarrierError, ExactHttpCarrier, HttpTransport};
use exact_js_ibex::upload::{RequestBody, Upload as Named};
use std::io::{BufRead, BufReader, Read, Write};
use std::net::{Ipv4Addr, TcpListener, TcpStream};
use std::os::fd::AsRawFd;
use std::path::Path;
use std::time::{Duration, Instant};

const MIB: usize = 1 << 20;
const GIVE_UP: Duration = Duration::from_secs(20);

pub(in crate::url_session) fn an_app_file_goes_out_in_parts(
    sender: &Sender<()>,
    owner: &HttpCalls<()>,
    home: &Path,
) {
    std::fs::create_dir_all(home.join("tmp")).unwrap();
    let app = App {
        sender,
        file: home.join("tmp/clip"),
        listener: TcpListener::bind((Ipv4Addr::LOCALHOST, 0)).unwrap(),
    };
    app.a_part_arrives_byte_for_byte_on_every_try();
    app.a_part_without_an_end_or_past_the_end();
    app.a_large_file_stays_out_of_memory();
    app.a_file_cut_short_fails_the_request();
    app.cancelling_closes_the_connection_and_the_file(owner);
}

struct App<'a> {
    sender: &'a Sender<()>,
    file: std::path::PathBuf,
    listener: TcpListener,
}

/// One request as the server reads it.
struct Received {
    head: String,
    socket: BufReader<TcpStream>,
}

impl Received {
    fn body(&mut self, len: usize) -> Vec<u8> {
        let mut body = vec![0; len];
        self.socket.read_exact(&mut body).unwrap();
        body
    }

    fn answer(mut self, reply: &str) {
        let socket = self.socket.get_mut();
        write!(socket, "HTTP/1.1 {reply}\r\nContent-Length: 0\r\n\r\n").unwrap();
    }
}

impl App<'_> {
    fn receive(&self) -> Received {
        let socket = accept(&self.listener);
        socket.set_read_timeout(Some(GIVE_UP)).unwrap();
        let mut socket = BufReader::new(socket);
        let mut head = String::new();
        while !head.ends_with("\r\n\r\n") {
            assert!(socket.read_line(&mut head).unwrap() > 0, "{head}");
        }
        Received {
            head: head.to_ascii_lowercase(),
            socket,
        }
    }

    fn origin(&self) -> String {
        format!("http://{}", self.listener.local_addr().unwrap())
    }

    /// Send a part through the carrier while `server` answers.
    fn put<T>(
        &self,
        part: AppFilePart,
        server: impl FnOnce(&Progress) -> T,
    ) -> (Result<u16, CarrierError>, T) {
        let grants = format!("net.fetch {}\nfs.read app:/tmp", self.origin());
        let policy = exact_grants::policy::AppGrantPolicy {
            app: exact_grants::GrantSet::parse(&grants).unwrap(),
            ..exact_grants::policy::AppGrantPolicy::empty()
        };
        let policy = Arc::new(policy.resolve(&Default::default()).unwrap());
        let session = exact_js_ibex::CapSecSession::new(policy);
        let carrier = ExactHttpCarrier::new(session, Arc::new(self.sender.clone()));
        let named = Named::new(part).unwrap();
        let progress = named.progress.clone();
        let url = format!("{}/part", self.origin());
        std::thread::scope(|scope| {
            let sent = scope.spawn(move || {
                let body = RequestBody::File(named);
                let reply = carrier.fetch("app", &url, "PUT", vec![], body, MIB)?;
                Ok(reply.status)
            });
            let served = server(&progress);
            (sent.join().unwrap(), served)
        })
    }

    fn part(&self, start: usize, end: Option<usize>) -> AppFilePart {
        AppFilePart {
            path: "app:/tmp/clip".into(),
            start: start as u64,
            end: end.map(|end| end as u64),
        }
    }

    fn a_part_arrives_byte_for_byte_on_every_try(&self) {
        let bytes: Vec<u8> = (0..12 * MIB).map(|i| (i * 31 / 7) as u8).collect();
        std::fs::write(&self.file, &bytes).unwrap();
        let (start, end) = (3 * MIB + 5, 8 * MIB + 5);
        for (replies, status) in [
            (vec!["307 Moved\r\nLocation: /moved", "503 Busy"], 503),
            (vec!["200 OK"], 200),
        ] {
            let (sent, ()) = self.put(self.part(start, Some(end)), |progress| {
                for reply in replies {
                    let mut received = self.receive();
                    let head = &received.head;
                    assert!(head.contains("\r\ncontent-length: 5242880\r\n"), "{head}");
                    assert!(!head.contains("transfer-encoding"), "{head}");
                    assert!(!head.contains("content-type"), "{head}");
                    let body = received.body(end - start);
                    assert!(body == bytes[start..end], "the part arrived changed");
                    let (loaded, total) = progress.read().unwrap();
                    assert!(loaded <= total && total == 5 * MIB as u64);
                    received.answer(reply);
                }
            });
            assert_eq!(sent.unwrap(), status);
        }
    }

    fn a_part_without_an_end_or_past_the_end(&self) {
        std::fs::write(&self.file, b"0123456789").unwrap();
        let (sent, ()) = self.put(self.part(7, None), |_| {
            let mut received = self.receive();
            assert_eq!(received.body(3), b"789");
            received.answer("201 Created");
        });
        assert_eq!(sent.unwrap(), 201);
        let missing = AppFilePart::whole("app:/tmp/none");
        for (part, why) in [
            (self.part(7, Some(11)), "10 bytes"),
            (missing, "No such file"),
        ] {
            let Err(CarrierError::Transport(refused)) = self.put(part, |_| ()).0 else {
                panic!("{why}");
            };
            assert!(refused.contains(why), "{refused}");
        }
        self.listener.set_nonblocking(true).unwrap();
        assert!(self.listener.accept().is_err(), "a refused part connected");
    }

    /// The server reads nothing until the sender has stopped, then all of it.
    fn a_large_file_stays_out_of_memory(&self) {
        const SIZE: usize = 128 * MIB;
        std::fs::File::create(&self.file)
            .and_then(|file| file.set_len(SIZE as u64))
            .unwrap();
        let before = footprint();
        let (sent, (held, peak)) = self.put(AppFilePart::whole("app:/tmp/clip"), |progress| {
            let mut received = self.receive();
            let held = settled(progress);
            let mut peak = footprint();
            let mut chunk = vec![0; MIB];
            for _ in 0..SIZE / MIB {
                received.socket.read_exact(&mut chunk).unwrap();
                peak = peak.max(footprint());
            }
            assert_eq!(settled(progress), SIZE as u64);
            received.answer("200 OK");
            (held, peak)
        });
        assert_eq!(sent.unwrap(), 200);
        assert!(held < 16 * MIB as u64, "sent {held} bytes nobody read");
        let grown = peak.saturating_sub(before);
        eprintln!("a 128 MiB upload took {} KiB of memory", grown / 1024);
        // Other tests share the process, so this only rules out holding the file.
        assert!(grown < 16 * MIB as u64, "{grown} bytes for the upload");
    }

    fn a_file_cut_short_fails_the_request(&self) {
        std::fs::write(&self.file, vec![1; 40 * MIB]).unwrap();
        let (sent, ended) = self.put(AppFilePart::whole("app:/tmp/clip"), |progress| {
            let mut received = self.receive();
            settled(progress);
            let file = std::fs::OpenOptions::new().write(true).open(&self.file);
            file.unwrap().set_len(20 * MIB as u64).unwrap();
            let mut rest = Vec::new();
            let _ = received.socket.read_to_end(&mut rest);
            rest.len()
        });
        let Err(CarrierError::Transport(why)) = sent else {
            panic!("a short body passed for the whole part");
        };
        assert!(why.contains("ended before its part"), "{why}");
        assert!(ended <= 20 * MIB, "{ended} bytes");
    }

    /// The open file carries a lock until the sender lets go of its last descriptor.
    fn cancelling_closes_the_connection_and_the_file(&self, owner: &HttpCalls<()>) {
        std::fs::write(&self.file, vec![2; 40 * MIB]).unwrap();
        let (opened, _) = self.sender.open_file("app:/tmp/clip").unwrap();
        assert!(lock(&opened, libc::LOCK_SH));
        let address = self.listener.local_addr().unwrap();
        let mut hop = request(&self.origin(), "127.0.0.1", address.port());
        hop.method = exact_grants::HttpMethod::Put;
        hop.file = Some(Arc::new(FilePart {
            file: opened,
            start: 0,
            len: 40 * MIB as u64,
            progress: Default::default(),
        }));
        let sender = self.sender.clone();
        let sent = std::thread::spawn(move || {
            let reply = sender.send_hop(&hop, address.ip(), &mut |_| Ok(()));
            reply.map(|reply| reply.status)
        });
        let mut received = self.receive();
        received.body(MIB);
        owner.finish(std::iter::once(0));
        assert!(sent.join().unwrap().is_err());
        let mut rest = Vec::new();
        let _ = received.socket.read_to_end(&mut rest);
        assert!(rest.len() < 39 * MIB, "the upload went on");
        let again = std::fs::File::open(&self.file).unwrap();
        let end = Instant::now() + GIVE_UP;
        while !lock(&again, libc::LOCK_EX | libc::LOCK_NB) {
            assert!(Instant::now() < end, "the sender kept the file open");
            std::thread::sleep(Duration::from_millis(5));
        }
        owner.issue(0, ());
    }
}

fn lock(file: &File, how: i32) -> bool {
    unsafe { libc::flock(file.as_raw_fd(), how) == 0 }
}

/// The bytes sent once the count has stood still for 200 ms.
fn settled(progress: &Progress) -> u64 {
    let end = Instant::now() + GIVE_UP;
    let mut last = (0, Instant::now());
    loop {
        let sent = progress.read().map_or(0, |(sent, _)| sent);
        if sent != last.0 {
            last = (sent, Instant::now());
        } else if sent > 0 && last.1.elapsed() > Duration::from_millis(200) {
            return sent;
        }
        assert!(Instant::now() < end, "nothing went out");
        std::thread::sleep(Duration::from_millis(5));
    }
}

pub(in crate::url_session) fn footprint() -> u64 {
    let mut usage = std::mem::MaybeUninit::<libc::rusage_info_v2>::zeroed();
    let pid = std::process::id() as i32;
    let read =
        unsafe { libc::proc_pid_rusage(pid, libc::RUSAGE_INFO_V2, usage.as_mut_ptr().cast()) };
    assert_eq!(read, 0);
    unsafe { usage.assume_init() }.ri_phys_footprint
}

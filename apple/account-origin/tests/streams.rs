//! A loopback feed checks its credential against the same login’s profile fetch.
#![cfg(all(target_vendor = "apple", feature = "account-streams"))]
mod support;
use exact_apple_account_origin::*;
use std::{
    ffi::c_void,
    io::{BufRead, BufReader, Write},
    net::{TcpListener, TcpStream},
    ptr::NonNull,
};
use support::{Origin, World};

#[derive(Default)]
struct Task {
    id: u64,
    wait: u32,
    request: String,
    closed: bool,
}

extern "C" fn start(
    context: *mut c_void,
    kind: u32,
    id: u64,
    _: u32,
    wait: u32,
    _: *const u8,
    _: usize,
) {
    if kind == 0 {
        unsafe {
            (*context.cast::<Task>()).id = id;
            (*context.cast::<Task>()).wait = wait;
        }
    }
}

extern "C" fn connect(context: *mut c_void, bytes: *const u8, len: usize) {
    let task = unsafe { &mut *context.cast::<Task>() };
    if bytes.is_null() {
        task.closed = true
    } else {
        task.request =
            String::from_utf8_lossy(unsafe { std::slice::from_raw_parts(bytes, len) }).into_owned();
    }
}

fn open(origin: &mut Origin, task: &mut Task) -> *mut c_void {
    let context = std::ptr::from_mut(task).cast();
    unsafe {
        let view = Origin::view(NonNull::from(origin));
        exact_account_view_take_streams(view, context, Some(start));
        if task.id != 0 {
            assert_eq!(
                exact_account_view_connect(view, task.id, context, connect),
                0
            );
        }
        view
    }
}

fn input(view: *mut c_void, id: u64, kind: u32, text: &str) {
    unsafe {
        exact_account_view_stream_input(view, id, kind, 200, text.as_ptr(), text.len(), 1.);
    }
}

#[test]
fn only_the_login_that_opened_the_stream_hears_it() {
    for ndjson in [false, true] {
        follow_login(ndjson);
    }
}

fn follow_login(ndjson: bool) {
    let server = TcpListener::bind("127.0.0.1:0").unwrap();
    let url = format!("http://{}/feed", server.local_addr().unwrap());
    let media = if ndjson {
        "application/x-ndjson"
    } else {
        "text/event-stream"
    };
    let world = feed(&url);
    let mut host = world.launch(Startup::Active);
    let sign_in = |host: &mut support::Host, account: &str| {
        host.sign_in(account);
        let rows = format!("feed record - - 60000 0 {}", u8::from(ndjson));
        host.engine().declare_event_streams(&rows);
        host.type_draft("listen");
    };
    let mut first = Task::default();
    let outside = open(&mut host.origin, &mut first);
    assert_eq!(first.id, 0);
    unsafe { exact_account_view_free(outside) };
    sign_in(&mut host, "acct-a");
    let old = open(&mut host.origin, &mut first);
    assert_ne!(first.id, 0);
    let mut client = TcpStream::connect(server.local_addr().unwrap()).unwrap();
    let (mut peer, _) = server.accept().unwrap();
    let mut fields = first.request.split_terminator('\0');
    assert_eq!(fields.next(), Some(url.as_str()));
    write!(client, "GET /feed HTTP/1.1\r\n").unwrap();
    while let Some(name) = fields.next() {
        write!(client, "{name}: {}\r\n", fields.next().unwrap()).unwrap();
    }
    write!(client, "\r\n").unwrap();
    let expected = format!("Authorization: Bearer {}", host.carrier.bearers()[0]);
    let headers: Vec<_> = BufReader::new(&peer)
        .lines()
        .map(Result::unwrap)
        .take_while(|l| !l.is_empty())
        .collect();
    assert!(headers.contains(&expected));
    assert!(headers.contains(&format!("Accept: {media}")));
    write!(peer, "HTTP/1.1 200 OK\r\nContent-Type: {media}\r\n\r\n").unwrap();
    let mut reader = BufReader::new(client);
    let mut response = String::new();
    for _ in 0..3 {
        reader.read_line(&mut response).unwrap();
    }
    let content_type = response
        .lines()
        .nth(1)
        .unwrap()
        .strip_prefix("Content-Type: ")
        .unwrap();
    input(old, first.id, 0, content_type);
    let mut send = |value: &str| {
        let json = format!(r#"{{"subject":"{value}"}}"#);
        if ndjson {
            writeln!(peer, "{json}").unwrap();
        } else {
            writeln!(peer, "data: {json}\n").unwrap();
        }
        let mut event = String::new();
        reader.read_line(&mut event).unwrap();
        if !ndjson {
            reader.read_line(&mut event).unwrap();
        }
        event
    };
    for value in ["one", "two"] {
        input(old, first.id, 1, &send(value));
        host.settle();
    }
    let title = |host: &mut support::Host| {
        host.engine()
            .slot("title")
            .unwrap()
            .as_str()
            .unwrap()
            .to_owned()
    };
    assert_eq!(title(&mut host), "onetwo");
    host.press("sign-out");
    assert!(first.closed);
    sign_in(&mut host, "acct-b");
    let mut second = Task::default();
    let new = open(&mut host.origin, &mut second);
    assert_eq!(second.id, first.id);
    assert!(second.request.contains(&host.carrier.bearers()[1]));
    assert!(first.request != second.request);
    input(new, second.id, 0, media);
    let late = send("late");
    input(old, first.id, 1, &late);
    host.settle();
    let isolated = |host: &mut support::Host| title(host).is_empty();
    assert!(isolated(&mut host));
    // Seed a carrier that routes by connection number alone.
    input(new, first.id, 1, &late);
    host.settle();
    assert!(!isolated(&mut host));
    assert_eq!(title(&mut host), "late");
    unsafe {
        exact_account_view_free(old);
        exact_account_view_free(new);
    }
}

fn feed(url: &str) -> World {
    let source = format!(
        r#"source changes() -> Profile:
  url "{url}"
  header "Authorization" "Bearer {{secret:auth.access_token}}"

"#
    );
    let feed = r#"  resource feed = changes() when draftText != "" as shape Profile else empty(subject="")
"#;
    World::new().with(
        false,
        &[
            ("collection notes:", &source),
            ("  resource wall =", feed),
            (
                "  action home:",
                "  action record:\n    title = title + feed.subject\n",
            ),
        ],
    )
}

#[test]
fn reconnect_uses_the_token_at_the_end_of_the_wait() {
    use exact_secrets::LeasedBackend;
    use std::sync::atomic::Ordering::SeqCst;

    let world = feed("https://feed.example/events");
    let mut host = world.launch(Startup::Active);
    host.carrier.hold.store(true, SeqCst);
    host.sign_in("acct-a");
    host.engine()
        .declare_event_streams("feed record - - 60000 1 0");
    host.type_draft("listen");
    let mut first = Task::default();
    let view = open(&mut host.origin, &mut first);
    assert_eq!(first.wait, 0);
    assert!(!first.request.is_empty());
    input(view, first.id, 2, "");
    assert!(
        first.closed,
        "a clean close must release the task before polling"
    );

    let mut next = Task::default();
    let context = std::ptr::from_mut(&mut next).cast();
    unsafe {
        exact_account_view_take_streams(view, context, Some(start));
    }
    assert_eq!(next.wait, 1000);
    assert_ne!(next.id, first.id);
    // While the reader waits, the held profile fetch gets a 401 and refreshes.
    world.provider().expire_access();
    host.carrier.release();
    host.settle();
    let tokens = host.carrier.bearers();
    assert_ne!(tokens[0], tokens[1]);
    assert!(first.request.contains(&tokens[0]));
    let backend = world.backend();
    let held = backend.lease().unwrap();
    let attempt = || unsafe { exact_account_view_connect(view, next.id, context, connect) };
    assert_eq!(attempt(), 1);
    assert!(next.request.is_empty());
    drop(held);
    host.settle();
    assert_eq!(attempt(), 0);
    assert!(next.request.contains(&tokens[1]));
    assert!(!next.request.contains(&tokens[0]));
    input(view, next.id, 4, "dropped");
    assert!(next.closed);
    unsafe { exact_account_view_free(view) };
}

#[test]
fn an_ungranted_header_is_refused_without_opening_the_connection() {
    let world = feed("https://feed.example/events");
    // Seed a launch record missing the manifest's grant.
    let mut launch = world.launching();
    launch.config.grants.clear();
    let mut host = world.launch_with(Startup::Active, launch);
    host.sign_in("acct-a");
    host.engine()
        .declare_event_streams("feed record - - 60000 0 0");
    host.type_draft("listen");
    let mut task = Task::default();
    let context = std::ptr::from_mut(&mut task).cast();
    unsafe {
        let view = Origin::view(NonNull::from(&mut host.origin));
        exact_account_view_take_streams(view, context, Some(start));
        assert_ne!(task.id, 0);
        assert_eq!(
            exact_account_view_connect(view, task.id, context, connect),
            2
        );
        assert_eq!(
            exact_account_view_connect(view, task.id, context, connect),
            3
        );
        exact_account_view_free(view);
    }
    assert!(task.request.is_empty() && !task.closed);
}

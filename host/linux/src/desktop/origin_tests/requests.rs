//! Requests of app.ts beside a collection, to a server of the test (LLP 1231.000 D25).
use super::*;
use std::io::{BufRead, BufReader, ErrorKind, Read, Write};
use std::net::{TcpListener, TcpStream};

const LIMIT: Duration = Duration::from_secs(20);

fn source() -> String {
    include_str!("../../../../../apps/notes/fixtures/local/app.contract")
        .replace(
            "  resource wall",
            "  mutation answer as shape string\n  resource read = ask(\"read\") as shape string else empty()\n  resource wall",
        )
        .replace(
            "  action add:",
            "  action go(kind: string):\n    send answer = ask(kind)\n  action add:",
        )
        .replace(
            "    column gap=8:",
            "    column gap=8:\n      button \"Fetch\" press=go(\"sent\")\n      button \"Fetch again\" press=go(\"again\")\n      text read\n      text match answer { case some(t) => t, case none => \"no answer\" }",
        )
}

fn project(server: &TcpListener) -> tempfile::TempDir {
    let root = tempfile::tempdir().unwrap();
    let origin = format!("http://{}", server.local_addr().unwrap());
    let script = format!(
        r#"import {{ fetch }} from "exact:http";
function ask(kind) {{
    try {{
        return kind + " " + fetch("{origin}/" + kind);
    }} catch (e) {{ return kind + " failed"; }}
}}
export {{ ask }};"#
    );
    std::fs::write(root.path().join("app.ts"), script).unwrap();
    std::fs::write(root.path().join("grants"), format!("net.fetch {origin}")).unwrap();
    root
}

/// The next request, read to its end. The window acts on a press once its newest frame shows.
#[track_caller]
fn next(server: &TcpListener, input: &Sender<Action>, pages: &mut Pages) -> (String, TcpStream) {
    let end = Instant::now() + LIMIT;
    server.set_nonblocking(true).unwrap();
    let socket = loop {
        match server.accept() {
            Ok((socket, _)) => break socket,
            Err(e) if e.kind() == ErrorKind::WouldBlock => {
                assert!(Instant::now() < end, "the app sent no request");
                while let Ok(Some(frame)) = pages.try_next() {
                    let id = frame.unwrap().receipt.id;
                    input.send(Action::Presented(id)).unwrap();
                }
                std::thread::sleep(Duration::from_millis(5));
            }
            Err(e) => panic!("{e}"),
        }
    };
    socket.set_nonblocking(false).unwrap();
    socket.set_read_timeout(Some(LIMIT)).unwrap();
    let mut reader = BufReader::new(socket);
    let mut line = String::new();
    reader.read_line(&mut line).unwrap();
    let mut field = String::from("-");
    while !field.trim().is_empty() {
        field.clear();
        reader.read_line(&mut field).unwrap();
    }
    (line, reader.into_inner())
}

fn reply(mut socket: &TcpStream) -> std::io::Result<()> {
    socket.write_all(b"HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhello")
}

/// Whether the window closed the connection. A cut one can read as reset.
fn closed(mut socket: &TcpStream) -> bool {
    match socket.read(&mut [0]) {
        Ok(n) => n == 0,
        Err(e) => e.kind() == ErrorKind::ConnectionReset,
    }
}

fn row(frame: &Frame, id: &str) -> Option<Target> {
    let mut controls = frame.controls.iter();
    let found = controls.find(|c| c.meta.test_id.as_deref() == Some(id));
    found.map(|c| c.target)
}

#[test]
fn seeded_a_collection_fetches_while_a_saved_row_changes_and_drops_a_late_reply() {
    let server = TcpListener::bind("127.0.0.1:0").unwrap();
    let root = project(&server);
    let source = source();
    let open = |check: &dyn Fn(&Sender<Action>, &mut Pages)| {
        device(root.path(), &source, LaunchUrl::default(), check)
    };
    open(&|input, pages| {
        let send = |action| input.send(action).unwrap();
        // A resource sends nothing, though the same function answers it.
        let first = wait_for(input, pages, |f| {
            target(f, "read failed").is_some() && target(f, "New note").is_some()
        });
        let field = target(&first, "New note").unwrap();
        send(Action::Presented(first.receipt.id));
        send(Action::Edit(field, 1, "Oak".into()));
        send(Action::Press(target(&first, "Add note").unwrap()));
        let listed = wait_for(input, pages, |f| row(f, "open-Oak").is_some());
        send(Action::Presented(listed.receipt.id));
        send(Action::Press(target(&listed, "Fetch").unwrap()));
        let (line, held) = next(&server, input, pages);
        assert_eq!(line, "GET /sent HTTP/1.1\r\n");

        // The row changes while the server holds its reply.
        send(Action::Press(row(&listed, "open-Oak").unwrap()));
        let opened = wait_for(input, pages, |f| target(f, "Title").is_some());
        send(Action::Presented(opened.receipt.id));
        send(Action::Edit(
            target(&opened, "Title").unwrap(),
            2,
            "Elm".into(),
        ));
        send(Action::Press(target(&opened, "Save").unwrap()));
        let saved = wait_for(input, pages, |f| row(f, "open-Elm").is_some());
        assert!(target(&saved, "no answer").is_some());
        send(Action::Presented(saved.receipt.id));
        reply(&held).unwrap();
        let both = wait_for(input, pages, |f| target(f, "sent hello").is_some());
        assert!(row(&both, "open-Elm").is_some());
        send(Action::Presented(both.receipt.id));

        // A newer call for the mutation ends the request of the one before.
        send(Action::Press(target(&both, "Fetch").unwrap()));
        let (_, replaced) = next(&server, input, pages);
        send(Action::Press(target(&both, "Fetch again").unwrap()));
        let (line, again) = next(&server, input, pages);
        assert!(closed(&replaced));
        assert_eq!(line, "GET /again HTTP/1.1\r\n");
        reply(&again).unwrap();
        let newest = wait_for(input, pages, |f| target(f, "again hello").is_some());
        send(Action::Presented(newest.receipt.id));
    });

    let late = std::cell::RefCell::new(None);
    open(&|input, pages| {
        let shown = wait_for(input, pages, |f| row(f, "open-Elm").is_some());
        input.send(Action::Presented(shown.receipt.id)).unwrap();
        input
            .send(Action::Press(target(&shown, "Fetch").unwrap()))
            .unwrap();
        *late.borrow_mut() = Some(next(&server, input, pages).1);
    });
    // The window has closed without waiting for the server, and with its connection.
    let late = late.take().unwrap();
    assert!(closed(&late));
    let _ = reply(&late);
    open(&|input, pages| {
        let shown = wait_for(input, pages, |f| row(f, "open-Elm").is_some());
        assert!(target(&shown, "no answer").is_some());
    });
}

#[test]
fn seeded_a_scripted_collection_opens_once_another_copy_closes() {
    let server = TcpListener::bind("127.0.0.1:0").unwrap();
    let root = project(&server);
    let source = source();
    let mut copy = None;
    device(root.path(), &source, LaunchUrl::default(), |_, pages| {
        page(pages);
        let (input, mut pages, handle) = launch(root.path(), &source, LaunchUrl::default());
        let refused = page(&mut pages).refusal.expect("the folder is in use");
        copy = Some((input, pages, handle, refused.id));
    });
    let (input, mut pages, handle, prompt) = copy.unwrap();
    input.send(Action::Retry(prompt)).unwrap();
    wait_for(&input, &mut pages, |f| target(f, "read failed").is_some());
    input.send(Action::End).unwrap();
    handle.join().unwrap().unwrap();
}

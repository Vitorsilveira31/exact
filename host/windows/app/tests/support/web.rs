//! The fixtures `frame`, `talk` and `pages` in the packaged program, with the WebView2 of this
//! computer. Its pages ask nothing of the network but of this test.
use super::*;
use std::{
    io::{BufRead, BufReader, Write},
    net::{TcpListener, TcpStream},
    sync::{
        atomic::{AtomicU32, Ordering},
        Arc,
    },
};
use windows::{
    Wdk::System::Threading::*,
    Win32::{Foundation::UNICODE_STRING, System::Diagnostics::ToolHelp::*},
};
use windows_core::Owned;

/// WebView2 asks for nothing of its own either, as far as it can be told to.
const QUIET: (&str, &str) = (
    "WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS",
    "--disable-background-networking --disable-component-update",
);

/// The number of each process, that of its parent, and the name of its program.
unsafe fn processes() -> Result<Vec<(u32, u32, String)>> {
    let list = Owned::new(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0)?);
    let mut entry = PROCESSENTRY32W {
        dwSize: size_of::<PROCESSENTRY32W>() as u32,
        ..Default::default()
    };
    let mut all = Vec::new();
    let mut more = Process32FirstW(*list, &mut entry);
    while more.is_ok() {
        let name = String::from_utf16_lossy(&entry.szExeFile);
        let name = name.split('\0').next().unwrap_or_default().to_owned();
        all.push((entry.th32ProcessID, entry.th32ParentProcessID, name));
        more = Process32NextW(*list, &mut entry);
    }
    Ok(all)
}

/// Every process that `parent` started, and those that they started.
unsafe fn started_by(parent: u32) -> Result<Vec<Owned<HANDLE>>> {
    let all = processes()?;
    let mut found = vec![parent];
    let mut at = 0;
    while let Some(&parent) = found.get(at) {
        // Windows gives the number of a process that ended to another one.
        for &(id, ..) in all.iter().filter(|(_, p, _)| *p == parent) {
            if !found.contains(&id) {
                found.push(id);
            }
        }
        at += 1;
    }
    let open = |&id: &u32| OpenProcess(PROCESS_SYNCHRONIZE, false, id).ok();
    let handles = found[1..].iter().filter_map(open);
    Ok(handles.map(|h| Owned::new(h)).collect())
}

/// Close the window, and expect that the web views end with it.
unsafe fn close(window: Window) -> Result<()> {
    let mut process = 0;
    GetWindowThreadProcessId(window.hwnd, Some(&mut process));
    let children = started_by(process)?;
    assert!(
        !children.is_empty(),
        "WebView2 runs in processes of its own"
    );
    window.close()?;
    for child in &children {
        assert_eq!(WaitForSingleObject(**child, ENDS), WAIT_OBJECT_0);
    }
    Ok(())
}

unsafe fn area(window: &Window, name: &str) -> RECT {
    let element = until(name, || window.find(name));
    element.CurrentBoundingRectangle().unwrap()
}

/// Every name in reading order, as a screen reader walks to it. A window that UI Automation finds
/// in two places gives a tree without an end.
unsafe fn read(window: &Window) -> Result<Vec<String>> {
    let walker = window.client.ControlViewWalker()?;
    let mut names = Vec::new();
    let mut next = Vec::from_iter(walker.GetFirstChildElement(&window.root));
    while let Some(element) = next.pop() {
        names.push(element.CurrentName()?.to_string());
        assert!(names.len() < 200, "the tree does not end: {names:?}");
        next.extend(walker.GetNextSiblingElement(&element));
        next.extend(walker.GetFirstChildElement(&element));
    }
    Ok(names)
}

fn frame(check: unsafe fn(&HSTRING, &Path) -> Result<()>) -> Result<()> {
    packaged("frame", check)
}

fn packaged(name: &str, check: unsafe fn(&HSTRING, &Path) -> Result<()>) -> Result<()> {
    let root = Path::new(env!("CARGO_MANIFEST_DIR")).join("tests/fixtures");
    let root = root.join(name);
    let source = std::fs::read_to_string(root.join("app.contract")).unwrap();
    let program = env!("CARGO_BIN_EXE_exact-windows-web");
    installed_from(&root, program, &source, Default::default(), check)
}

#[test]
#[ignore = "requires a signed-in Windows session for UI Automation"]
fn seeded_a_document_is_read_in_its_place_and_ends_with_the_window() -> Result<()> {
    unsafe fn check(desktop: &HSTRING, program: &Path) -> Result<()> {
        let window = Window::open_with(desktop, program, Some(&[QUIET]))?;
        window.shows("Terms are ready");
        window.shows("Notes 1");
        // A document has its texts once a client has asked for them, also when it is scrolled away.
        window.shows("Terms of use");
        window.shows("First note");
        let names = read(&window)?;
        let texts = ["Before", "Terms of use", "After", "First note", "Notes 1"];
        let read = names.iter().filter(|name| texts.contains(&name.as_str()));
        assert_eq!(read.collect::<Vec<_>>(), texts, "{names:?}");
        let [before, words, after] =
            ["Before", "Terms of use", "After"].map(|name| area(&window, name));
        let frame = area(&window, "Terms");
        assert!(before.bottom <= frame.top && frame.bottom <= after.top);
        assert!(frame.left <= words.left && words.right <= frame.right);
        assert!(frame.top <= words.top && words.bottom <= frame.bottom);
        // A picture of 30 units, two paragraphs of 79 and the margins, inside the border.
        let scale = GetDpiForWindow(window.hwnd) as f32 / 96.;
        let height = (frame.bottom - frame.top) as f32 / scale;
        assert!((height - 206.).abs() <= 2., "{height}");
        // Two windows of one app keep the files of WebView2 in one folder.
        let other = Window::open_with(desktop, program, Some(&[QUIET]))?;
        other.shows("Terms of use");
        other.close()?;
        close(window)
    }
    frame(check)
}

#[test]
#[ignore = "requires a signed-in Windows session for UI Automation"]
fn seeded_each_document_loads_once_and_runs_no_script() -> Result<()> {
    unsafe fn check(desktop: &HSTRING, program: &Path) -> Result<()> {
        let window = Window::open_with(desktop, program, Some(&[QUIET]))?;
        window.shows("First note");
        window.shows("Notes 1");
        // The link would leave the app's own document.
        let link: IUIAutomationInvokePattern = window.pattern("Outside", UIA_InvokePatternId);
        link.Invoke()?;
        window.press("Replace")?;
        window.shows("Second note");
        window.shows("Notes 2");
        assert!(window.find("First note").is_none());
        window.press("Spoil")?;
        window.shows("This document is unavailable.");
        window.shows("Terms of use");
        assert!(window.find("A script ran").is_none());
        window.shows("Notes 2");
        close(window)
    }
    frame(check)
}

#[test]
#[ignore = "requires a signed-in Windows session for UI Automation"]
fn seeded_a_missing_runtime_is_named_in_place_of_the_document() -> Result<()> {
    unsafe fn check(desktop: &HSTRING, program: &Path) -> Result<()> {
        // WebView2 looks for a runtime in this folder alone.
        let empty = tempfile::tempdir().unwrap();
        let folder = empty.path().to_str().unwrap();
        let runtime = ("WEBVIEW2_BROWSER_EXECUTABLE_FOLDER", folder);
        let window = Window::open_with(desktop, program, Some(&[QUIET, runtime]))?;
        window.shows("Terms: This part needs the Microsoft Edge WebView2 Runtime. Install it from https://developer.microsoft.com/microsoft-edge/webview2, then open this app again.");
        window.shows("Notes 0");
        window.close()
    }
    frame(check)
}

/// How many messages the fixture `talk` says that it had.
unsafe fn count(window: &Window) -> Result<u32> {
    let names = window.names()?.into_iter().map(|name| name.to_string());
    let mut counts = names.filter_map(|name| name.strip_prefix("Heard ")?.parse().ok());
    Ok(counts.next().expect("the count of messages"))
}

#[test]
#[ignore = "requires a signed-in Windows session for UI Automation"]
fn seeded_the_scripts_of_a_document_talk_with_the_app_alone() -> Result<()> {
    unsafe fn check(desktop: &HSTRING, program: &Path) -> Result<()> {
        let window = Window::open_with(desktop, program, Some(&[QUIET]))?;
        // Each of the two documents with scripts says a word when it opens.
        window.shows("Heard 2");
        window.press("Greet")?;
        window.shows("Heard hello");
        window.shows("Last: You said hello");
        // A minimized window goes on. A longer text and an object do not arrive.
        let size = |command: u32| {
            let command = WPARAM(command as usize);
            PostMessageW(Some(window.hwnd), WM_SYSCOMMAND, command, LPARAM(0))
        };
        size(SC_MINIMIZE)?;
        until("the window to be minimized", || {
            IsIconic(window.hwnd).as_bool().then_some(())
        });
        window.press("Measure")?;
        window.shows(&format!("Last: {}", "\u{e9}".repeat(2048)));
        window.shows("Heard 4");
        size(SC_RESTORE)?;
        // 64 of 70 in a second, and one in the next.
        window.press("Hurry")?;
        window.shows("Last: rested");
        window.shows("Heard 69");
        window.press("Leave")?;
        window.shows("Last: stayed: connect-src false 0");
        // The posts wait for the document that the same action opens.
        window.press("Replace")?;
        window.shows("Last: Second heard two");
        window.shows("Heard 72");
        window.press("End")?;
        window.shows("Ended 1");
        // The document goes on posting. Neither side hears the other again.
        let heard = count(&window)?;
        window.press("Greet")?;
        window.press("Replace")?;
        window.shows(&format!("Heard {}", heard + 2));
        window.shows("Last: Second heard two");
        assert_eq!(count(&window)?, heard + 2);
        window.shows("Ended 1");
        // A source that cannot show ends the last document. The next one starts as before.
        window.press("Spoil")?;
        window.shows("This document is unavailable.");
        window.press("Replace")?;
        window.shows(&format!("Heard {}", heard + 4));
        window.shows("Ended 1");
        close(window)
    }
    packaged("talk", check)
}

/// Answer for `pages.test` on this computer alone, and return the port.
fn serve() -> u16 {
    let files = Path::new(env!("CARGO_MANIFEST_DIR")).join("tests/fixtures/pages");
    let read = |name| std::fs::read(files.join(name)).unwrap();
    let key = rustls::pki_types::PrivatePkcs8KeyDer::from(read("key.der"));
    let config = rustls::ServerConfig::builder()
        .with_no_client_auth()
        .with_single_cert(vec![read("cert.der").into()], key.into());
    let config = Arc::new(config.unwrap());
    let listener = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = listener.local_addr().unwrap().port();
    let visits = Arc::new(AtomicU32::new(0));
    std::thread::spawn(move || {
        // A browser can open a connection and say nothing on it.
        for stream in listener.incoming().flatten() {
            let (config, visits) = (config.clone(), visits.clone());
            std::thread::spawn(move || answer(stream, config, &visits));
        }
    });
    port
}

fn answer(
    stream: TcpStream,
    config: Arc<rustls::ServerConfig>,
    visits: &AtomicU32,
) -> std::io::Result<()> {
    let session = rustls::ServerConnection::new(config).unwrap();
    let mut stream = BufReader::new(rustls::StreamOwned::new(session, stream));
    let mut asked = String::new();
    stream.read_line(&mut asked)?;
    let mut line = String::from("more");
    while !line.trim().is_empty() {
        line.clear();
        stream.read_line(&mut line)?;
    }
    // The browser asks for a password after this answer.
    let members = "401 Unauthorized\r\nWWW-Authenticate: Basic realm=\"members\"";
    let (status, body) = match asked.split(' ').nth(1) {
        Some("/one") => (
            "200 OK",
            r#"<p>Page one<p id="ran"></p><a href="/two">Two</a><script>ran.textContent = "A script ran"</script>"#.to_owned(),
        ),
        Some("/two") => {
            let visit = visits.fetch_add(1, Ordering::Relaxed) + 1;
            ("200 OK", format!(r#"<p>Page two, visit {visit}</p><a href="/one">One</a>"#))
        }
        _ => (members, "<p>Members only".to_owned()),
    };
    let stream = stream.get_mut();
    write!(
        stream,
        "HTTP/1.1 {status}\r\nContent-Type: text/html\r\nContent-Length: {}\r\nConnection: close\r\n\r\n{body}",
        body.len()
    )?;
    stream.conn.send_close_notify();
    stream.flush()
}

/// The command line of a process, which Windows writes behind the description of it.
unsafe fn command(process: HANDLE) -> Result<String> {
    let mut room = vec![0u64; 8192];
    let (into, size) = (room.as_mut_ptr().cast(), (room.len() * 8) as u32);
    let class = ProcessCommandLineInformation;
    NtQueryInformationProcess(process, class, into, size, &mut 0).ok()?;
    let text = &*room.as_ptr().cast::<UNICODE_STRING>();
    let text = std::slice::from_raw_parts(text.Buffer.0, text.Length as usize / 2);
    Ok(String::from_utf16_lossy(text))
}

/// End the browser that the window's own program started. Windows can give the number of a
/// process to another one, so every check uses the handle that ends it.
unsafe fn end_browser(window: &Window) -> Result<()> {
    const BROWSER: &str = "msedgewebview2.exe";
    let mut parent = 0;
    GetWindowThreadProcessId(window.hwnd, Some(&mut parent));
    let mut found = processes()?;
    found.retain(|(_, of, name)| *of == parent && name.eq_ignore_ascii_case(BROWSER));
    let [(id, ..)] = found[..] else {
        panic!("not one browser: {found:?}");
    };
    let access = PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_SYNCHRONIZE | PROCESS_TERMINATE;
    let browser = Owned::new(OpenProcess(access, false, id)?);
    let mut basic = PROCESS_BASIC_INFORMATION::default();
    let (into, size) = ((&raw mut basic).cast(), size_of_val(&basic) as u32);
    NtQueryInformationProcess(*browser, ProcessBasicInformation, into, size, &mut 0).ok()?;
    assert_eq!(basic.InheritedFromUniqueProcessId, parent as usize);
    let (mut path, mut length) = ([0; 1024], 1024);
    let into = windows_core::PWSTR(path.as_mut_ptr());
    QueryFullProcessImageNameW(*browser, PROCESS_NAME_WIN32, into, &mut length)?;
    let path = String::from_utf16_lossy(&path[..length as usize]).to_lowercase();
    assert!(path.ends_with(&format!("\\{BROWSER}")), "{path}");
    let folder = kept(&format!("test.exact.desktop{}", std::process::id())).join("webview");
    let folder = folder.to_str().unwrap().to_lowercase();
    let command = command(*browser)?.to_lowercase();
    let (_, data) = command.split_once("--user-data-dir=").expect("a folder");
    let data = data.trim_start_matches('"');
    assert!(data.starts_with(&folder), "{data} is not in {folder}");
    TerminateProcess(*browser, 1)?;
    assert_eq!(WaitForSingleObject(*browser, ENDS), WAIT_OBJECT_0);
    Ok(())
}

#[test]
#[ignore = "requires a signed-in Windows session for UI Automation"]
fn seeded_a_web_page_loads_moves_and_starts_again() -> Result<()> {
    unsafe fn check(desktop: &HSTRING, program: &Path) -> Result<()> {
        let (name, quiet) = QUIET;
        // Every other name leads nowhere.
        let rules = format!("MAP pages.test:443 127.0.0.1:{}, MAP * ~NOTFOUND", serve());
        let arguments =
            format!(r#"{quiet} --ignore-certificate-errors --host-resolver-rules="{rules}""#);
        let window = Window::open_with(desktop, program, Some(&[(name, &arguments)]))?;
        window.shows("Page one");
        window.shows("A script ran");
        window.shows("Loaded 1");
        window.shows("Notes 1");
        // Nobody is asked for a password.
        window.shows("Members only");
        let follow = |name: &str| -> Result<()> {
            let link: IUIAutomationInvokePattern = window.pattern(name, UIA_InvokePatternId);
            link.Invoke()
        };
        follow("Two")?;
        window.shows("Page two, visit 1");
        window.shows("Loaded 2");
        // The app loads the page again that the person went to.
        window.press("Again")?;
        window.shows("Page two, visit 2");
        window.shows("Loaded 3");
        window.press("Fresh")?;
        window.shows("Page two, visit 3");
        window.shows("Loaded 4");

        // Each `iframe` starts again when the app reloads it or gives it another source.
        end_browser(&window)?;
        window.shows("Page: This page stopped working.");
        window.shows("Members: This page stopped working.");
        window.press("Renote")?;
        window.shows("A note");
        window.shows("Notes 2");
        window.shows("Page: This page stopped working.");
        window.press("Enter")?;
        window.shows("Members only");
        window.press("Second")?;
        window.shows("Page two, visit 4");
        window.shows("Loaded 5");
        follow("One")?;
        window.shows("Loaded 6");
        window.press("Again")?;
        window.shows("Loaded 7");
        window.shows("Page one");

        // A reload in the action that names another page does not bring back the last one.
        follow("Two")?;
        window.shows("Page two, visit 5");
        window.shows("Loaded 8");
        window.press("First")?;
        window.shows("Loaded 9");
        window.shows("Page one");
        // A page that failed runs no `load`.
        window.shows("Entered 0");
        close(window)
    }
    packaged("pages", check)
}

/// The window that takes the keys of the document in the `iframe` with this name. The search
/// stays below the app's own window.
unsafe fn browser(window: &Window, name: &str) -> HWND {
    let below = |parent: HWND, after: Option<HWND>, class| {
        FindWindowExW(Some(parent), after, class, None).expect("a window in the app's own")
    };
    let frame = area(window, name);
    let mut place = None;
    let place = loop {
        let next = below(window.hwnd, place, windows_core::w!("STATIC"));
        let mut at = RECT::default();
        GetWindowRect(next, &mut at).unwrap();
        if frame.top <= at.top && at.bottom <= frame.bottom {
            break next;
        }
        place = Some(next);
    };
    let outer = below(place, None, windows_core::w!("Chrome_WidgetWin_0"));
    let inner = below(outer, None, windows_core::w!("Chrome_WidgetWin_1"));
    assert!(IsChild(window.hwnd, inner).as_bool());
    inner
}

/// Post a key, given with its scan code, to one window. No other window can get it.
unsafe fn key(to: HWND, (key, scan): (usize, isize)) -> Result<()> {
    let down = 1 | scan << 16;
    PostMessageW(Some(to), WM_KEYDOWN, WPARAM(key), LPARAM(down))?;
    PostMessageW(Some(to), WM_KEYUP, WPARAM(key), LPARAM(down | 3 << 30))
}

/// Whether the app's own window has the keyboard, as its thread has it.
unsafe fn keyboard(window: &Window) -> Option<()> {
    let mut process = 0;
    let thread = GetWindowThreadProcessId(window.hwnd, Some(&mut process));
    // Zero would ask about the window that the signed-in person uses.
    assert!(thread != 0 && process == GetProcessId(*window.process.0));
    let mut info = GUITHREADINFO {
        cbSize: size_of::<GUITHREADINFO>() as u32,
        ..Default::default()
    };
    GetGUIThreadInfo(thread, &mut info).ok()?;
    (info.hwndFocus == window.hwnd).then_some(())
}

#[test]
#[ignore = "requires a signed-in Windows session for UI Automation"]
fn seeded_tab_goes_through_a_document() -> Result<()> {
    const TAB: (usize, isize) = (0x09, 0x0f);
    const ENTER: (usize, isize) = (0x0d, 0x1c);
    const F8: (usize, isize) = (0x77, 0x42);
    unsafe fn check(desktop: &HSTRING, program: &Path) -> Result<()> {
        let window = Window::open_with(desktop, program, Some(&[QUIET]))?;
        let app = window.hwnd;
        window.shows("Links: ready");
        window.shows("Nothing to press");
        let (links, empty) = (browser(&window, "Links"), browser(&window, "Empty"));
        // To the first button, and on into the document.
        key(app, TAB)?;
        key(app, TAB)?;
        window.shows("Links: focus first");
        key(links, TAB)?;
        window.shows("Links: focus second");
        key(links, TAB)?;
        // A document without a link is one stop.
        window.shows("Empty: entered");
        key(empty, TAB)?;
        window.shows("Empty: left");
        until("the page to have the keyboard", || keyboard(&window));
        key(app, ENTER)?;
        window.shows("Presses 1");

        // The document gets the keyboard without Tab. A shortcut of the app opens a dialog, which
        // takes the keyboard and gives it back.
        until("Second", || window.find("Second")).SetFocus()?;
        window.shows("Links: focus second");
        key(links, F8)?;
        window.shows("Behind: left");
        until("the page to have the keyboard", || keyboard(&window));
        key(app, ENTER)?;
        window.shows("Remove");
        window.shows("Links: focus second");
        assert!(keyboard(&window).is_none());
        // A shortcut removes the document that has the keyboard.
        key(links, F8)?;
        until("the document to go", || {
            window.find("Links").is_none().then_some(())
        });
        until("the page to have the keyboard", || keyboard(&window));
        window.shows("Presses 1");
        close(window)
    }
    packaged("tab", check)
}

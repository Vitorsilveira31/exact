//! The fixtures `frame` and `talk` in the packaged program, with the WebView2 of this computer.
//! Its pages ask the network for nothing.
use super::*;
use windows::Win32::System::Diagnostics::ToolHelp::*;
use windows_core::Owned;

/// WebView2 asks for nothing of its own either, as far as it can be told to.
const QUIET: (&str, &str) = (
    "WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS",
    "--disable-background-networking --disable-component-update",
);

/// Every process that `parent` started, and those that they started.
unsafe fn started_by(parent: u32) -> Result<Vec<Owned<HANDLE>>> {
    let list = Owned::new(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0)?);
    let mut entry = PROCESSENTRY32W {
        dwSize: size_of::<PROCESSENTRY32W>() as u32,
        ..Default::default()
    };
    let mut all = Vec::new();
    let mut more = Process32FirstW(*list, &mut entry);
    while more.is_ok() {
        all.push((entry.th32ParentProcessID, entry.th32ProcessID));
        more = Process32NextW(*list, &mut entry);
    }
    let mut found = vec![parent];
    let mut at = 0;
    while let Some(&parent) = found.get(at) {
        // Windows gives the number of a process that ended to another one.
        for &(_, id) in all.iter().filter(|(p, _)| *p == parent) {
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
        assert_eq!(WaitForSingleObject(**child, 8000), WAIT_OBJECT_0);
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

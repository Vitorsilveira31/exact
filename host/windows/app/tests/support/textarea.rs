use super::*;
use windows::Win32::Graphics::Gdi::{
    ClientToScreen, CreateRectRgn, DeleteObject, GetWindowRgn, RectInRegion,
};

pub(super) unsafe fn focus(window: &Window) -> Result<HWND> {
    until("Note", || window.find("Note")).SetFocus()?;
    Ok(until("the editor", || {
        let child = FindWindowExW(Some(window.hwnd), None, None, None).ok()?;
        IsWindowVisible(child).as_bool().then_some(child)
    }))
}

/// The first line that the editor has drawn. It is empty while a drawing is due.
unsafe fn first_line(client: &IUIAutomation, editor: HWND) -> Option<String> {
    let element = client.ElementFromHandle(editor).ok()?;
    let text: IUIAutomationTextPattern = element.GetCurrentPatternAs(UIA_TextPatternId).ok()?;
    let shown = text.GetVisibleRanges().ok()?.GetElement(0).ok()?;
    let shown = shown.GetText(-1).ok()?.to_string();
    Some(shown.lines().next()?.trim_end().to_owned())
}

#[test]
#[ignore = "requires a signed-in Windows session for UI Automation"]
fn seeded_a_textarea_keeps_the_caret_inside_narrow_padding() -> Result<()> {
    const PAGE: &str = r#"component App:
  view:
    textarea aria-label="Note" appearance="none" padding=1 width=200 height=90
"#;
    unsafe fn check(desktop: &HSTRING, program: &Path) -> Result<()> {
        let window = Window::open_dev(desktop, program)?;
        let editor = focus(&window)?;
        let caret = || {
            let info = thread_input(&window)?;
            (info.hwndCaret == editor).then_some(info.rcCaret)
        };
        let first = until("initial caret", caret);
        PostMessageW(Some(editor), WM_KEYDOWN, WPARAM(13), LPARAM(1))?;
        let next = until("next line", || caret().filter(|r| r.top > first.top));
        let region = CreateRectRgn(0, 0, 0, 0);
        GetWindowRgn(editor, region);
        let visible = RectInRegion(region, &next).as_bool();
        DeleteObject(region.into()).ok()?;
        assert!(visible, "caret {next:?} outside the editor region");
        window.close()
    }
    packaged(env!("CARGO_BIN_EXE_exact-windows-standard"), PAGE, check)
}

#[test]
#[ignore = "requires a signed-in Windows session for UI Automation"]
fn seeded_a_textarea_reveals_the_caret_after_menu_undo() -> Result<()> {
    const PAGE: &str = r#"component App:
  state note = ""
  action write(v: string):
    note = v
  view:
    scroll width=300 height=200:
      textarea value=note input=write aria-label="Note" width=200 height=600 flex-shrink=0
      button "Clear" -exact-menu="edit" press=write("")
"#;
    unsafe fn check(desktop: &HSTRING, program: &Path) -> Result<()> {
        let window = Window::open_dev(desktop, program)?;
        let editor = focus(&window)?;
        let note: IUIAutomationValuePattern = window.pattern("Note", UIA_ValuePatternId);
        PostMessageW(Some(editor), WM_CHAR, WPARAM(b'a' as usize), LPARAM(1))?;
        until("typed text", || {
            (note.CurrentValue().ok()?.to_string() == "a").then_some(())
        });
        let top = scroll_past_start(&window, editor)?;
        PostMessageW(
            Some(editor),
            WM_SYSCHAR,
            WPARAM(b'e' as usize),
            LPARAM((1 << 29) | 1),
        )?;
        let menu = until("Edit menu", || {
            let menu = FindWindowExW(None, None, windows_core::w!("#32768"), None).ok()?;
            IsWindowVisible(menu).as_bool().then_some(menu)
        });
        PostMessageW(Some(menu), WM_CHAR, WPARAM(b'u' as usize), LPARAM(1))?;
        until("undo", || {
            note.CurrentValue().ok()?.is_empty().then_some(())
        });
        until("the caret after undo", || top().filter(|&y| y >= 0));
        window.close()
    }
    packaged(env!("CARGO_BIN_EXE_exact-windows-standard"), PAGE, check)
}

/// Read where the editor starts, measured from the top of the page.
unsafe fn top_of(window: &Window, editor: HWND) -> Result<impl Fn() -> Option<i32>> {
    let page = corner(window)?.y;
    Ok(move || {
        let mut area = RECT::default();
        GetWindowRect(editor, &mut area).ok()?;
        Some(area.top - page)
    })
}

unsafe fn corner(window: &Window) -> Result<POINT> {
    let mut corner = POINT::default();
    ClientToScreen(window.hwnd, &mut corner).ok()?;
    Ok(corner)
}

unsafe fn scroll_past_start(window: &Window, editor: HWND) -> Result<impl Fn() -> Option<i32>> {
    let client = corner(window)?;
    let top = top_of(window, editor)?;
    let down = WPARAM((-120i32 as u32 as usize) << 16 & 0xffff_ffff);
    let point = LPARAM(((client.y + 10) as isize) << 16 | (client.x + 10) as isize);
    until("the first row to leave the port", || {
        SendMessageW(editor, WM_MOUSEWHEEL, Some(down), Some(point));
        top().filter(|&y| y < 0)
    });
    Ok(top)
}

#[test]
#[ignore = "requires a signed-in Windows session for UI Automation"]
fn seeded_a_textarea_reveals_the_caret_after_an_app_rewrite() -> Result<()> {
    const PAGE: &str = r#"component App:
  state note = ""
  action write(v: string):
    note = v.toUpperCase()
  view:
    scroll width=300 height=200:
      textarea value=note input=write aria-label="Note" width=200 height=600 flex-shrink=0
"#;
    unsafe fn check(desktop: &HSTRING, program: &Path) -> Result<()> {
        let window = Window::open_dev(desktop, program)?;
        let editor = focus(&window)?;
        let top = scroll_past_start(&window, editor)?;
        PostMessageW(Some(editor), WM_CHAR, WPARAM(b'a' as usize), LPARAM(1))?;
        let note: IUIAutomationValuePattern = window.pattern("Note", UIA_ValuePatternId);
        until("the app rewrite", || {
            (note.CurrentValue().ok()?.to_string() == "A").then_some(())
        });
        until("the rewritten caret to return", || {
            top().filter(|&y| y >= 0)
        });
        window.close()
    }
    packaged(env!("CARGO_BIN_EXE_exact-windows-standard"), PAGE, check)
}

#[test]
#[ignore = "requires a signed-in Windows session for UI Automation"]
fn seeded_a_client_writes_lines_through_the_textarea_value_pattern() -> Result<()> {
    const PAGE: &str = r#"component App:
  state note = ""
  action write(v: string):
    note = v
  view:
    column:
      textarea value=note input=write aria-label="Note" width=200 height=90
      input aria-label="Other"
"#;
    unsafe fn check(desktop: &HSTRING, program: &Path) -> Result<()> {
        let window = Window::open_dev(desktop, program)?;
        let note: IUIAutomationValuePattern = window.pattern("Note", UIA_ValuePatternId);
        let lines = BSTR::from("one\r\ntwo");
        note.SetValue(&lines)?;
        until("normalized lines", || {
            (note.CurrentValue().ok()?.to_string() == "one\ntwo").then_some(())
        });
        let other: IUIAutomationValuePattern = window.pattern("Other", UIA_ValuePatternId);
        assert!(other.SetValue(&lines).is_err());
        window.close()
    }
    packaged(env!("CARGO_BIN_EXE_exact-windows-standard"), PAGE, check)
}

#[test]
#[ignore = "requires a signed-in Windows session for UI Automation"]
fn seeded_typing_goes_on_when_the_app_rewrites_a_textarea_and_its_label() -> Result<()> {
    const PAGE: &str = r#"component App:
  state note = ""
  action write(v: string):
    note = v.toUpperCase()
  view:
    scroll width=300 height=200:
      textarea value=note input=write aria-label=`Note ${note.length}` width=200 height=90
      text `Holds ${note}`
      box width=20 height=2000
"#;
    unsafe fn check(desktop: &HSTRING, program: &Path) -> Result<()> {
        let window = Window::open_dev(desktop, program)?;
        until("the field", || window.find("Note 0")).SetFocus()?;
        let mut old = HWND::default();
        for (key, held) in ["", "A", "AB", "ABC"].into_iter().enumerate() {
            // Each write also changes the label, which takes another editor.
            let editor = until("the next editor", || {
                let child = FindWindowExW(Some(window.hwnd), None, None, None).ok()?;
                let next = child != old && IsWindowVisible(child).as_bool();
                let drawn = held.is_empty() || first_line(&window.client, child)? == held;
                (next && drawn).then_some(child)
            });
            if !held.is_empty() {
                window.shows(&format!("Holds {held}"));
            }
            if held.len() < 3 {
                let key = WPARAM(usize::from(b'a') + key);
                PostMessageW(Some(editor), WM_CHAR, key, LPARAM(1))?;
            }
            old = editor;
        }
        // The text fits, so the wheel over it turns the page.
        let holds = until("the text", || window.find("Holds ABC"));
        let before = holds.CurrentBoundingRectangle()?.top;
        let down = WPARAM((-120i32 as u32 as usize) << 16 & 0xffff_ffff);
        until("the page to scroll", || {
            let editor = FindWindowExW(Some(window.hwnd), None, None, None).ok()?;
            let mut over = RECT::default();
            GetWindowRect(editor, &mut over).ok()?;
            let at = LPARAM(((over.top + 4) as isize) << 16 | (over.left + 4) as isize);
            SendMessageW(editor, WM_MOUSEWHEEL, Some(down), Some(at));
            let holds = window.find("Holds ABC")?;
            (holds.CurrentBoundingRectangle().ok()?.top < before).then_some(())
        });
        window.close()
    }
    packaged(env!("CARGO_BIN_EXE_exact-windows-standard"), PAGE, check)
}

#[test]
#[ignore = "requires a signed-in Windows session for UI Automation"]
fn seeded_a_textarea_hands_the_wheel_to_the_page_after_fractional_rows() -> Result<()> {
    const PAGE: &str = r#"component App:
  view:
    scroll width=300 height=200:
      textarea value="NOTE" aria-label="Note" width=200 height=90 appearance="none" padding=0 font-size=16 line-height=1.4 flex-shrink=0
      box height=600 width=20 flex-shrink=0
"#;
    unsafe fn check(desktop: &HSTRING, program: &Path) -> Result<()> {
        let window = Window::open_dev(desktop, program)?;
        let editor = focus(&window)?;
        until("first row", || {
            first_line(&window.client, editor).filter(|s| s == "row 0")
        });
        let _ = scroll_past_start(&window, editor)?;
        window.close()
    }
    let lines = (0..40)
        .map(|n| format!("row {n}"))
        .collect::<Vec<_>>()
        .join("\\n");
    packaged(
        env!("CARGO_BIN_EXE_exact-windows-standard"),
        &PAGE.replace("NOTE", &lines),
        check,
    )
}

#[test]
#[ignore = "requires a signed-in Windows session for UI Automation"]
fn seeded_a_textarea_returns_to_the_line_it_was_left_at() -> Result<()> {
    const PAGE: &str = r#"component App:
  state note = "NOTE"
  state size = 0
  action write(v: string):
    note = v
    size = v.length
  view:
    column gap=8 align-items="start":
      textarea value=note input=write aria-label="Note" width=200 height=90
      input aria-label="Other"
      text `Size ${size}`
"#;
    unsafe fn check(desktop: &HSTRING, program: &Path) -> Result<()> {
        let window = Window::open_dev(desktop, program)?;
        let focus = |name: &str, old: HWND| {
            until(name, || window.find(name)).SetFocus().unwrap();
            until("the editor", || {
                let child = FindWindowExW(Some(window.hwnd), None, None, None).ok()?;
                (child != old && IsWindowVisible(child).as_bool()).then_some(child)
            })
        };
        let top = |editor, line: &str| {
            until(line, || {
                first_line(&window.client, editor).filter(|l| l == line)
            })
        };
        let note = focus("Note", HWND::default());
        top(note, "row 0");
        let down = WPARAM((-120i32 as u32 as usize) << 16 & 0xffff_ffff);
        for _ in 0..3 {
            SendMessageW(note, WM_MOUSEWHEEL, Some(down), None);
        }
        let left = until("a later row", || {
            first_line(&window.client, note).filter(|l| l != "row 0")
        });
        let other = focus("Other", note);
        let note = focus("Note", other);
        top(note, &left);
        // Typing goes to the caret, which is still at the start, and shows it.
        for key in ['x', '\r'] {
            let (message, key) = match key {
                '\r' => (WM_KEYDOWN, 0x0d),
                key => (WM_CHAR, key as usize),
            };
            PostMessageW(Some(note), message, WPARAM(key), LPARAM(1))?;
        }
        window.shows(&format!("Size {}", lines().encode_utf16().count() + 2));
        top(note, "x");
        window.close()
    }
    fn lines() -> String {
        (0..40).map(|n| format!("row {n}\n")).collect()
    }
    let page = PAGE.replace("NOTE", &lines().replace('\n', "\\n"));
    packaged(env!("CARGO_BIN_EXE_exact-windows-standard"), &page, check)
}

#[test]
#[ignore = "requires a signed-in Windows session for UI Automation"]
fn seeded_the_page_follows_the_caret_and_not_a_write_of_the_apps_own() -> Result<()> {
    const PAGE: &str = r#"component App:
  state note = "NOTE"
  state n = 0
  action write(v: string):
    note = v
  action load:
    note = `load ${n}\nNOTE`
    n = n + 1
  task loads mount:
    every(300ms, load)
  view:
    scroll width=300 height=200:
      textarea value=note input=write aria-label="Note" width=200 height=800 flex-shrink=0
"#;
    unsafe fn check(desktop: &HSTRING, program: &Path) -> Result<()> {
        const UP: (usize, isize) = (0x26, 0x48);
        let window = Window::open_dev(desktop, program)?;
        let editor = focus(&window)?;
        let load = || {
            until("the app's text", || {
                let line = first_line(&window.client, editor)?;
                line.strip_prefix("load ")?.parse::<u32>().ok()
            })
        };
        let top = top_of(&window, editor)?;
        // Each load puts the caret at the end of the text, below the page's edge.
        let first = load();
        until("two more loads", || (load() > first + 1).then_some(()));
        assert!(top().unwrap() >= 0, "the page moved by itself");
        key(editor, UP)?;
        until("the page to follow the caret", || top().filter(|&y| y < 0));
        window.close()
    }
    let rows: String = (0..30).map(|n| format!("row {n}\\n")).collect();
    let page = PAGE.replace("NOTE", &rows);
    packaged(env!("CARGO_BIN_EXE_exact-windows-standard"), &page, check)
}

#[test]
#[ignore = "requires a signed-in Windows session for UI Automation"]
fn seeded_a_closed_section_keeps_the_selection_and_undo_of_its_field() -> Result<()> {
    const PAGE: &str = r#"component App:
  state noted = false
  state note = ""
  state turns = 0
  action changed(e: ToggleEvent):
    noted = e.newState == "open"
    turns = turns + 1
  view:
    column gap=8 align-items="start":
      details open=noted toggle=changed:
        summary "Add note"
        textarea bind=note aria-label="Note" width=200 height=60
      text `${turns} turns`
"#;
    unsafe fn check(desktop: &HSTRING, program: &Path) -> Result<()> {
        let window = Window::open_dev(desktop, program)?;
        let section: IUIAutomationExpandCollapsePattern =
            window.pattern("Add note", UIA_ExpandCollapsePatternId);
        let opened = |state| {
            until("the section", || {
                (section.CurrentExpandCollapseState().ok()? == state).then_some(())
            })
        };
        opened(ExpandCollapseState_Collapsed);
        assert!(window.find("Note").is_none());
        section.Expand()?;
        opened(ExpandCollapseState_Expanded);
        let editor = focus(&window)?;
        for letter in *b"oats" {
            PostMessageW(Some(editor), WM_CHAR, WPARAM(letter.into()), LPARAM(1))?;
        }
        let holds = |text: &str| {
            until("the text", || {
                let note = window.find("Note")?;
                let note: IUIAutomationValuePattern =
                    note.GetCurrentPatternAs(UIA_ValuePatternId).ok()?;
                (note.CurrentValue().ok()?.to_string() == text).then_some(())
            })
        };
        holds("oats");
        let text = |editor| {
            let element = window.client.ElementFromHandle(editor)?;
            element.GetCurrentPatternAs::<IUIAutomationTextPattern>(UIA_TextPatternId)
        };
        let part = text(editor)?.DocumentRange()?;
        part.FindText(&"at".into(), false, false)?.Select()?;

        // The editor leaves with its section, and the window has the keyboard again.
        section.Collapse()?;
        opened(ExpandCollapseState_Collapsed);
        until("the editor to close", || {
            (!IsWindow(Some(editor)).as_bool()).then_some(())
        });
        until("the window to take the keys", || keyboard(&window));
        window.shows("2 turns");

        // The summary has the focus, so a held key opens the section, and does so once.
        for held in [0, 1, 1, 1] {
            let bits = LPARAM(1 | held << 30);
            PostMessageW(Some(window.hwnd), WM_KEYDOWN, WPARAM(0x0d), bits)?;
        }
        opened(ExpandCollapseState_Expanded);
        holds("oats");
        assert!(FindWindowExW(Some(window.hwnd), None, None, None).is_err());

        let editor = focus(&window)?;
        let selected = text(editor)?.GetSelection()?.GetElement(0)?.GetText(-1)?;
        assert_eq!(selected.to_string(), "at");
        PostMessageW(Some(editor), WM_UNDO, WPARAM(0), LPARAM(0))?;
        holds("");
        window.shows("3 turns");
        window.close()
    }
    packaged(env!("CARGO_BIN_EXE_exact-windows-standard"), PAGE, check)
}

#[test]
#[ignore = "requires a signed-in Windows session for UI Automation"]
fn a_password_range_waits_for_the_keyboard_and_replaces_one_bullet() -> Result<()> {
    const PAGE: &str = r#"component App:
  state secret = "a👍🏽b"
  action choose:
    focus("secret")
    setSelectionRange("secret", 1, 3, "backward")
  view:
    column:
      input type="password" id="secret" bind=secret aria-label="Secret" width=200 height=32
      button "Choose" press=choose
      text `Replaced ${secret == "axb"}`
"#;
    unsafe fn check(desktop: &HSTRING, program: &Path) -> Result<()> {
        let window = Window::open_dev(desktop, program)?;
        let choose: IUIAutomationInvokePattern = window.pattern("Choose", UIA_InvokePatternId);
        ShowWindowAsync(window.hwnd, SW_HIDE).ok()?;
        window.wait_visible(false);
        choose.Invoke()?;
        let editor = until("the password editor", || {
            FindWindowExW(Some(window.hwnd), None, None, None).ok()
        });
        assert!(thread_input(&window).unwrap().hwndFocus.is_invalid());
        ShowWindowAsync(window.hwnd, SW_SHOW).ok()?;
        until("keyboard focus", || {
            (thread_input(&window)?.hwndFocus == editor).then_some(())
        });
        PostMessageW(Some(editor), WM_CHAR, WPARAM(b'x'.into()), LPARAM(1))?;
        window.shows("Replaced true");
        window.close()
    }
    packaged(env!("CARGO_BIN_EXE_exact-windows-standard"), PAGE, check)
}

#[test]
#[ignore = "requires a signed-in Windows session for UI Automation"]
fn action_selects_and_typing_replaces_only_the_named_word() -> Result<()> {
    const PAGE: &str = r#"component App:
  state line = "😀猫B"
  state note = "😀犬C"
  action first:
    focus("line")
    setSelectionRange("line", 2, 3)
  action second:
    focus("note")
    note = "😀犬D"
    setSelectionRange("note", 2, 3, "backward")
  view:
    column:
      input id="line" bind=line aria-label="Line" width=200 height=32
      textarea id="note" bind=note aria-label="Note" width=200 height=60
      button "First" press=first
      button "Second" press=second
      text `Both ${line} ${note}`
"#;
    unsafe fn check(desktop: &HSTRING, program: &Path) -> Result<()> {
        let window = Window::open_dev(desktop, program)?;
        for (button, word, result) in [
            ("First", "猫", "Both 😀xB 😀犬C"),
            ("Second", "犬", "Both 😀xB 😀xD"),
        ] {
            if button == "Second" {
                until("Note", || window.find("Note")).SetFocus()?;
                let editor = until("the focused note", || {
                    let child = thread_input(&window)?.hwndFocus;
                    (first_line(&window.client, child)? == "😀犬C").then_some(child)
                });
                PostMessageW(
                    Some(editor),
                    WM_CONTEXTMENU,
                    WPARAM(editor.0 as usize),
                    LPARAM(-1),
                )?;
                until("the field menu", || {
                    let info = thread_input(&window)?;
                    (info.hwndMenuOwner == editor).then_some(())
                });
                window.press(button)?;
                window.shows("Both 😀xB 😀犬D");
                PostMessageW(Some(editor), WM_CANCELMODE, WPARAM(0), LPARAM(0))?;
            } else {
                window.press(button)?;
            }
            let editor = until("the selected word", || {
                let child = FindWindowExW(Some(window.hwnd), None, None, None).ok()?;
                let element = window.client.ElementFromHandle(child).ok()?;
                let text: IUIAutomationTextPattern =
                    element.GetCurrentPatternAs(UIA_TextPatternId).ok()?;
                let range = text.GetSelection().ok()?.GetElement(0).ok()?;
                (range.GetText(-1).ok()?.to_string() == word).then_some(child)
            });
            PostMessageW(Some(editor), WM_CHAR, WPARAM(b'x'.into()), LPARAM(1))?;
            window.shows(result);
        }
        window.close()
    }
    packaged(env!("CARGO_BIN_EXE_exact-windows-standard"), PAGE, check)
}

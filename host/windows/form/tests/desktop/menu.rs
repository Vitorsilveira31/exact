//! Open the shortcut menu of a field in Windows' own menu loop and choose by key.
use super::*;

#[test]
#[ignore = "run alone in a signed-in Windows session with TSF"]
fn seeded_the_menu_of_a_field_runs_the_command_of_a_key() -> Result<()> {
    reflow::run(include_str!("../../letter.contract"), Trial::FieldMenu)
}

pub(super) unsafe fn check(window: &Window, events: &Receiver<Event>) -> Result<()> {
    unsafe extern "system" fn give_up(_: HWND, _: u32, _: usize, _: u32) {
        let _ = EndMenu();
    }
    window.activate(1);
    let note = &window.children().fields[1];
    let store = note.store();
    let original = store.value()?;
    let whole = 0..original.encode_utf16().count();
    // The loop takes the message that waits. Windows itself makes WM_CONTEXTMENU from a real
    // Menu key, Shift+F10 or right click.
    let open = |message, w: usize| {
        let to = if message == WM_CLOSE {
            window.hwnd
        } else {
            note.hwnd
        };
        PostMessageW(Some(to), message, WPARAM(w), LPARAM(1)).unwrap();
        let guard = SetTimer(None, 0, 8000, Some(give_up));
        let field = Some(WPARAM(note.hwnd.0 as usize));
        SendMessageW(note.hwnd, WM_CONTEXTMENU, field, Some(LPARAM(-1)));
        KillTimer(None, guard).unwrap();
    };
    let choose = |key: VIRTUAL_KEY| open(WM_KEYDOWN, key.0 as usize);
    choose(VK_A);
    assert_eq!(store.selection(), whole);
    choose(VK_ESCAPE);
    assert_eq!(store.selection(), whole, "Escape changed the selection");
    choose(VK_D);
    assert!(store.value()?.is_empty());
    choose(VK_U);
    assert_eq!(store.value()?, original);
    choose(VK_R);
    assert!(store.value()?.is_empty());
    let edits = events.try_iter().filter(|e| matches!(e, Event::Edit(_)));
    assert_eq!(edits.count(), 3);
    open(WM_CLOSE, 0);
    assert!(window.closing());
    Ok(())
}

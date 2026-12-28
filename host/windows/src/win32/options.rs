//! The system menu that lists a select's options (LLP 1271.002 D5).
//!
//! The engine posts the options it shows. The window's thread returns one.
use super::*;
use crate::tree::{Action, Id};
use display::host::choosing::{Choices, MenuRow};
use std::sync::atomic::Ordering;

pub(super) const SHOW: u32 = WM_APP + 44;

struct Request {
    id: Id,
    list: Choices,
    /// The select's box in client pixels.
    under: display::Rect,
    /// The menu lines up with the right edge of the select, and its rows start there.
    rtl: bool,
    version: u64,
}

#[derive(Default)]
pub(crate) struct Pending {
    request: Option<Request>,
    /// The select whose menu is open.
    pub open: Option<Id>,
}

pub(super) fn queue<C: crate::Sources>(handle: usize, display: &mut Display<C>) {
    let Some(node) = display.host.take_opened() else {
        return;
    };
    let host = &display.host;
    let targets = &display.view.targets;
    let shown = host.presented().into_iter().flat_map(|p| &p.controls);
    let place = shown.filter(|c| c.node == node).next_back();
    let (Some(place), Some(list), Some(id)) = (place, host.choices(node), Id::of(host, node))
    else {
        return;
    };
    let grid = display::frame::Grid::new(host.size(), display.view.shown);
    let request = Request {
        id,
        list,
        under: grid.rect(place.rect),
        rtl: host.reads_leftward(node),
        version: targets.version.load(Ordering::Acquire),
    };
    let mut pending = targets.options.lock().unwrap();
    if pending.open.is_none() {
        pending.request = Some(request);
        // Without the message the list stays closed, and another press asks again.
        unsafe { PostMessageW(handle as HWND, SHOW, 0, 0) };
    }
}

/// The menu with a command for each option, counted from 1, and a mark on the chosen one. A heading
/// has no command, and Windows sends nothing for a grayed row.
pub(crate) fn build(list: &Choices) -> Option<menu::Popup> {
    let menu = menu::Popup::new()?;
    for (at, row) in (0..).zip(list.rows()) {
        match row {
            MenuRow::Heading(label) => menu.add(0, label, MF_GRAYED)?,
            MenuRow::GroupEnd => menu.add(0, "", MF_SEPARATOR)?,
            MenuRow::Option(index, option) => {
                let text = match option.lines() {
                    // The text after a tab stands in a column of its own.
                    (title, Some(line)) => format!("{title}\t{line}"),
                    (title, None) => title.to_owned(),
                };
                let flags = if option.enabled { 0 } else { MF_GRAYED };
                menu.add(index + 1, &text, flags)?;
                if list.selected == Some(index) {
                    // The range is this row alone: a heading between the options has no command.
                    unsafe { CheckMenuRadioItem(menu.0, at, at, at, MF_BYPOSITION) };
                }
            }
        }
    }
    Some(menu)
}

pub(super) unsafe fn show(hwnd: HWND, targets: &Targets) -> Option<Message> {
    let request = targets.options.lock().unwrap().request.take()?;
    let live = || targets.version.load(Ordering::Acquire) == request.version;
    let under = request.under;
    let mut corner = POINT {
        x: under.x,
        y: under.y + under.h,
    };
    // A reader can open the list while a field still holds the focus.
    let focus = GetFocus();
    let focused = focus == hwnd || IsChild(hwnd, focus) != 0;
    if !focused || !live() || ClientToScreen(hwnd, &mut corner) == 0 {
        return None;
    }
    let menu = build(&request.list)?;
    // Keep the menu off the select when it has to open upward.
    let keep = TPMPARAMS {
        cbSize: size_of::<TPMPARAMS>() as u32,
        rcExclude: RECT {
            left: corner.x,
            top: corner.y - under.h,
            right: corner.x + under.w,
            bottom: corner.y,
        },
    };
    // The menu runs its own message loop. Hold no lock during it.
    targets.options.lock().unwrap().open = Some(request.id);
    // Not seen on a screen: this expects the default alignment to put the right edge of a mirrored
    // menu at `x`. Microsoft's page does not say how the flags act together.
    let (x, layout) = match request.rtl {
        true => (keep.rcExclude.right, TPM_LAYOUTRTL),
        false => (keep.rcExclude.left, 0),
    };
    let flags = TPM_RETURNCMD | TPM_NONOTIFY | TPM_VERTICAL | layout;
    let command = TrackPopupMenuEx(menu.0, flags, x, corner.y, hwnd, &keep);
    targets.options.lock().unwrap().open = None;
    let choice = request
        .list
        .options
        .get(usize::try_from(command).ok()?.checked_sub(1)?)?;
    // The engine compares the option with the page as it is now.
    Some(targets.act(request.id, Action::Choose(choice.clone())))
}

#[cfg(test)]
#[test]
fn a_heading_has_no_command_and_an_explanation_stands_in_a_column() {
    use display::host::choosing::{Choice, OptionGroup};
    let option = |title: &str| Choice {
        node: 0,
        generation: 0,
        title: title.into(),
        value: title.into(),
        enabled: true,
    };
    let list = Choices {
        options: ["Basic", "Listening\t\nAudio & text", "None"]
            .map(option)
            .into(),
        selected: Some(1),
        groups: vec![OptionGroup {
            label: "Suggested".into(),
            options: 1..2,
        }],
    };
    let menu = build(&list).unwrap();
    let row = |at| unsafe {
        let mut text = [0u16; 64];
        let len = GetMenuStringW(menu.0, at, text.as_mut_ptr(), 64, MF_BYPOSITION);
        let state = GetMenuState(menu.0, at, MF_BYPOSITION);
        let text = String::from_utf16(&text[..len as usize]).unwrap();
        (
            GetMenuItemID(menu.0, at as i32),
            text,
            state & MF_GRAYED != 0,
        )
    };
    let checked = |at| unsafe { GetMenuState(menu.0, at, MF_BYPOSITION) } & MF_CHECKED != 0;
    assert_eq!(
        [0, 1, 2, 3, 4].map(checked),
        [false, false, true, false, false]
    );
    assert_eq!(unsafe { GetMenuItemCount(menu.0) }, 5);
    assert_eq!(row(0), (1, "Basic".into(), false));
    assert_eq!(row(1), (0, "Suggested".into(), true));
    assert_eq!(row(2), (2, "Listening\tAudio && text".into(), false));
    assert_ne!(
        unsafe { GetMenuState(menu.0, 3, MF_BYPOSITION) } & MF_SEPARATOR,
        0
    );
    assert_eq!(row(4), (3, "None".into(), false));
}

//! A text service that edits as the Windows emoji picker does. The picker itself belongs to the
//! signed-in desktop and opens only for a real key, so no test opens it.
use super::*;
use std::mem::ManuallyDrop;
use windows::Win32::UI::TextServices::*;
use windows_core::{implement, Interface, Ref};

#[implement(ITfCompositionSink)]
struct Ended;

impl ITfCompositionSink_Impl for Ended_Impl {
    fn OnCompositionTerminated(&self, _: u32, _: Ref<ITfComposition>) -> Result<()> {
        Ok(())
    }
}

#[implement(ITfEditSession)]
struct Pick(ITfContext);

impl ITfEditSession_Impl for Pick_Impl {
    fn DoEditSession(&self, cookie: u32) -> Result<()> {
        unsafe {
            let mut selected = [TF_SELECTION::default()];
            let mut count = 0;
            let first = TF_DEFAULT_SELECTION;
            self.0
                .GetSelection(cookie, first, &mut selected, &mut count)?;
            let [selected] = selected;
            let range = ManuallyDrop::into_inner(selected.range).ok_or(E_UNEXPECTED)?;
            let owner: ITfContextComposition = self.0.cast()?;
            let sink: ITfCompositionSink = Ended.into();
            let composition = owner.StartComposition(cookie, &range, &sink)?;
            range.SetText(cookie, 0, &"🦊".encode_utf16().collect::<Vec<_>>())?;
            composition.EndComposition(cookie)?;
            // The picker selects the end of its text after the composition.
            range.Collapse(cookie, TF_ANCHOR_END)?;
            let at = TF_SELECTION {
                range: ManuallyDrop::new(Some(range)),
                style: TF_SELECTIONSTYLE {
                    ase: TF_AE_END,
                    ..Default::default()
                },
            };
            let result = self.0.SetSelection(cookie, std::slice::from_ref(&at));
            drop(ManuallyDrop::into_inner(at.range));
            result
        }
    }
}

#[test]
#[ignore = "requires a signed-in Windows session with TSF"]
fn seeded_a_service_replaces_a_selection_as_one_edit() -> Result<()> {
    for limit in [4, 3] {
        replace(limit)?;
    }
    Ok(())
}

/// Whether the window waits for a paint, which this then takes away.
fn asked(hwnd: HWND) -> Result<bool> {
    use windows::Win32::Graphics::Gdi::*;
    unsafe {
        let asked = GetUpdateRect(hwnd, None, false).as_bool();
        ValidateRect(Some(hwnd), None).ok()?;
        Ok(asked)
    }
}

fn replace(limit: usize) -> Result<()> {
    let window = window()?;
    let hwnd = window.0;
    show(hwnd)?;
    let field = Field {
        session: 1,
        generation: 2,
        node: 3,
    };
    let mut doc = Document::new(field, 1, "a_b").unwrap().with_limit(limit);
    doc.select(1..2).unwrap();
    let store = Store::new(hwnd, doc);
    store.enable_history();
    store.repaint_on_service_edit();
    let binding = Binding::focus(&store)?;
    let area = RECT {
        left: 16,
        top: 16,
        right: 464,
        bottom: 54,
    };
    let line = Line::new()?;
    line.paint(&store, area, 96)?;
    let before = pixels(hwnd, area);
    let context = binding.context();
    let pick: ITfEditSession = Pick(context.clone()).into();
    let write = TF_ES_SYNC | TF_ES_READWRITE;
    asked(hwnd)?;
    assert!(!asked(hwnd)?);
    unsafe { context.RequestEditSession(binding.client(), &pick, write)? }.ok()?;
    assert!(asked(hwnd)?, "the edit of a service needs a paint");
    line.paint(&store, area, 96)?;
    let edits = store.take_edits();
    assert_eq!(edits.len(), if limit == 4 { 1 } else { 2 });
    assert_eq!(edits[0].inserted, "🦊");
    assert_eq!(edits[0].replaced, 1..2);
    assert!(edits[0].composing);
    if limit == 3 {
        // One unit too long: the field takes it back.
        assert!(!edits[1].composing);
        assert_eq!(edits[1].replaced, 1..3);
        assert_eq!(edits[1].inserted, "_");
        assert_eq!(store.selection(), 1..2);
        assert!(pixels(hwnd, area) == before);
        assert!(!store.undo()?);
        return Ok(());
    }
    assert_eq!(store.selection(), 3..3);
    assert!(pixels(hwnd, area) != before);
    assert!(store.undo()?);
    assert_eq!(store.selection(), 1..2);
    assert_eq!(store.value()?, "a_b");
    assert!(!store.undo()?);
    assert!(store.redo()?);
    store.navigate(Motion::SelectAll, false)?;
    assert_eq!(store.selected_text()?, "a🦊b");
    Ok(())
}

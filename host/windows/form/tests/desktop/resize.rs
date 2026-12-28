use super::*;

pub(super) unsafe fn settle(field: HWND) -> Result<RECT> {
    let restored = std::time::Instant::now();
    let mut info = GUITHREADINFO {
        cbSize: size_of::<GUITHREADINFO>() as u32,
        ..Default::default()
    };
    loop {
        GetGUIThreadInfo(GetWindowThreadProcessId(field, None), &mut info)?;
        if info.hwndCaret == field {
            return caret(field);
        }
        assert!(
            restored.elapsed().as_secs() < 10,
            "missing caret after reflow"
        );
        paint(field)?;
    }
}

pub(super) unsafe fn check_resize(
    window: &Window,
    form: &mut Form,
    events: &Receiver<Event>,
    show: impl Fn(&mut Form, Page, Option<Viewport>, bool) -> bool,
) -> Result<()> {
    let hwnd = window.hwnd;
    let initial = Viewport::read(hwnd)?;
    let mut outer = RECT::default();
    GetWindowRect(hwnd, &mut outer)?;
    let widen = |extra| {
        SetWindowPos(
            hwnd,
            None,
            0,
            0,
            outer.right - outer.left + extra,
            outer.bottom - outer.top,
            SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE,
        )
    };
    let resize = || window.handle(hwnd, WM_SIZE, WPARAM(SIZE_RESTORED as usize), LPARAM(0));
    let next_size = || match events.try_recv() {
        Ok(Event::Paint(view)) => view,
        _ => panic!("expected one pending repaint"),
    };
    window.activate(0);
    let name = &window.children().fields[0];
    let start = caret(name.hwnd)?;
    let type_char = |ch: char| name.handle(window, WM_CHAR, WPARAM(ch as usize), LPARAM(0));

    // Hold the engine before dequeueing, then hold the presenter reply.
    let unrelated = form.stage().unwrap();
    resize()?;
    // Mark the inner stroke of the focus ring, outside the text clip.
    let edge = || held::pixel(name.hwnd, 1, false);
    let focused = edge();
    let marker = held::pixel(name.hwnd, 1, true);
    assert_ne!(focused, marker);
    type_char('A')?;
    assert_eq!(edge(), marker, "typing repainted the frame");
    name.handle(window, WM_PAINT, WPARAM(0), LPARAM(0))?;
    assert_eq!(edge(), focused);
    for _ in 0..512 {
        resize()?;
    }
    assert!(next_size() == initial);
    show(form, unrelated, Some(initial), false);
    let (pending, displayed) = held::frame(hwnd, form.stage().unwrap(), initial, || {
        widen(32)?;
        let first = caret(name.hwnd)?;
        assert!(first.left > start.left);
        type_char('B')?;
        widen(64)?;
        let second = caret(name.hwnd)?;
        assert!(second.left > first.left);
        window.activate(1);
        caret(window.children().fields[1].hwnd)?;
        assert_ne!(edge(), focused);
        window.activate(0);
        assert_eq!(edge(), focused);
        assert_eq!(caret(name.hwnd)?, second);
        Ok(())
    })?;
    let latest = Viewport::read(hwnd)?;
    assert_ne!(latest.pixels, initial.pixels);
    let second = caret(name.hwnd)?;

    // A stale frame still owes the new viewport a paint.
    show(form, pending, displayed, true);
    for expected in ["A", "B"] {
        let Event::Edit(edit) = events.try_recv().unwrap() else {
            panic!("redraw overtook edit")
        };
        assert_eq!(edit.inserted, expected);
        form.edit(edit).unwrap();
    }
    assert!(next_size() == latest);
    assert!(events.try_recv().is_err());

    let settle = |form: &mut Form, before: Viewport, view: Viewport, label| {
        form.resize(view.size()).unwrap();
        let mut requested = false;
        for _ in 0..3 {
            let page = form.stage().unwrap();
            let echoed = page.labels.iter().any(|l| l.text == label);
            let current = form.size() == view.size();
            let target = if current { view } else { before };
            assert_eq!(form.size(), target.size());
            let stale = show(form, page, Some(target), current && !requested);
            requested |= current;
            if !stale {
                assert!(requested);
                assert!(echoed);
                UpdateWindow(name.hwnd).ok()?;
                return caret(name.hwnd);
            }
        }
        panic!("resize never settled");
    };
    assert_eq!(settle(form, initial, latest, "AB")?, second);
    assert_eq!(name.store().selection(), 2..2);
    assert!(events.try_recv().is_err());
    assert_eq!(name.handle(window, WM_UNDO, WPARAM(0), LPARAM(0))?.0, 1);
    let Event::Edit(undo) = events.try_recv().unwrap() else {
        panic!("missing undo")
    };
    assert_eq!(undo.replaced, 0..2);
    form.edit(undo).unwrap();
    widen(0)?;
    assert!(next_size() == initial);
    assert_eq!(settle(form, latest, initial, "Name preview")?, start);
    assert_eq!(name.store().selection(), 0..0);
    let old_scale = Viewport {
        dpi: initial.dpi + 24,
        ..initial
    };
    let (stale, displayed) = held::frame(hwnd, form.stage().unwrap(), old_scale, || Ok(()))?;
    show(form, stale, displayed, false);
    assert!(next_size() == initial);
    // The window returns to the original size while the reply is in flight.
    let (mut skipped, displayed) = held::frame(hwnd, form.stage().unwrap(), initial, || widen(32))?;
    widen(0)?;
    let area = name.area.get();
    skipped.fields[0].area.x += 5;
    show(form, skipped, displayed, true);
    assert_eq!(
        name.area.get(),
        area,
        "installed a field from an unseen frame"
    );
    assert!(next_size() == initial);
    held::typing(window, form, events, initial, show)
}

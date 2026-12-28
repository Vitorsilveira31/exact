use super::*;

/// How far the dark ink of a window reaches from its first column to its last.
unsafe fn ink(hwnd: HWND) -> Option<i32> {
    let mut area = RECT::default();
    GetClientRect(hwnd, &mut area).ok()?;
    let dc = GetDC(Some(hwnd));
    let inked = |x: &i32| (0..area.bottom).any(|y| GetPixel(dc, *x, y).0 & 255 < 128);
    let mut columns = (0..area.right).filter(inked);
    let first = columns.next();
    let last = columns.next_back();
    ReleaseDC(Some(hwnd), dc);
    Some(last? + 1 - first?)
}

#[test]
#[ignore = "requires a signed-in Windows session for UI Automation"]
fn seeded_the_editor_of_a_field_keeps_the_packed_font() -> Result<()> {
    unsafe fn check(desktop: &HSTRING, program: &Path) -> Result<()> {
        SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        let window = Window::open_dev(desktop, program)?;
        let scale = GetDpiForWindow(window.hwnd) as f32 / 96.;
        let editor = textarea::focus(&window)?;
        // Core Text gives this text 104 in the same file. Segoe UI, whose digits all have the
        // same width, needs about 155.
        let mut last = None;
        let fits = soon(|| {
            last = ink(editor).map(|wide| wide as f32 / scale);
            last.filter(|wide| (90. ..=115.).contains(wide))
        });
        assert!(fits.is_some(), "the text is {last:?} wide");
        window.close()
    }
    let root = tempfile::tempdir().unwrap();
    let assets = root.path().join("assets");
    std::fs::create_dir(&assets).unwrap();
    let inter = "../../../web/tests/fixtures/InterVariable.ttf";
    let inter = Path::new(env!("CARGO_MANIFEST_DIR")).join(inter);
    std::fs::copy(inter, assets.join("Inter.ttf")).unwrap();
    let source = r##"font "Inter" = "assets/Inter.ttf"

component App:
  view:
    input value="111111" aria-label="Note" appearance="none" font-family="Inter, system-ui" font-size=48 color="#000000" background-color="#ffffff" width=300 height=80
"##;
    let program = env!("CARGO_BIN_EXE_exact-windows-standard");
    let entry = root.path().join("app.contract");
    std::fs::write(&entry, source).unwrap();
    let plan = contract::compile_path(&entry).unwrap();
    let window = Default::default();
    installed_plan(root.path(), program, source, plan, window, check)
}

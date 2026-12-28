//! Keys that the window of the packaged program gives to `keydown` (LLP 1271.002 D6).
use super::*;

const PAGE: &str = r#"component App:
  state log = ""
  state name = ""
  action hear(k: string, e: KeyboardEvent):
    log = `${log}${k} `
  action pick(k: string):
    log = `${log}field:${k} `
  action rename(v: string):
    name = v
  view:
    column keydown=hear align-items="start":
      input value=name input=rename keydown=pick aria-label="Name"
      text `Heard ${log}.`
      text `Typed ${name}.`
"#;

#[test]
#[ignore = "requires a signed-in Windows session for UI Automation"]
fn seeded_the_page_hears_letters_and_a_field_keeps_its_own() -> Result<()> {
    unsafe fn check(desktop: &HSTRING, program: &Path) -> Result<()> {
        const A: (usize, isize) = (0x41, 0x1e);
        const BACKSPACE: (usize, isize) = (0x08, 0x0e);
        const LEFT: (usize, isize) = (0x25, 0x4b);
        const DOWN: (usize, isize) = (0x28, 0x50);
        const ESCAPE: (usize, isize) = (0x1b, 0x01);
        let window = Window::open_dev(desktop, program)?;
        window.shows("Heard .");
        key(window.hwnd, A)?;
        key(window.hwnd, BACKSPACE)?;
        window.shows("Heard a Backspace .");

        until("the field", || window.find("Name")).SetFocus()?;
        let editor = until("the editor", || {
            let child = FindWindowExW(Some(window.hwnd), None, None, None).ok()?;
            IsWindowVisible(child).as_bool().then_some(child)
        });
        // The field takes the letter and the arrow that moves its caret.
        for stroke in [A, LEFT, DOWN, ESCAPE] {
            key(editor, stroke)?;
        }
        window.shows("Heard a Backspace field:ArrowDown field:Escape .");
        window.shows("Typed a.");
        window.close()
    }
    packaged(env!("CARGO_BIN_EXE_exact-windows-standard"), PAGE, check)
}

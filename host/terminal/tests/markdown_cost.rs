//! What a Markdown text that no cell shows costs a revision (P1).
use exact_terminal::{Host, Key, Mode};
use std::alloc::{GlobalAlloc, Layout, System};
use std::cell::Cell;

struct Counting;
thread_local! {
    static ALLOCATIONS: Cell<usize> = const { Cell::new(0) };
}
// SAFETY: every call forwards to the system allocator unchanged.
unsafe impl GlobalAlloc for Counting {
    unsafe fn alloc(&self, layout: Layout) -> *mut u8 {
        let _ = ALLOCATIONS.try_with(|c| c.set(c.get() + 1));
        System.alloc(layout)
    }
    unsafe fn dealloc(&self, ptr: *mut u8, layout: Layout) {
        System.dealloc(ptr, layout)
    }
}
#[global_allocator]
static COUNTING: Counting = Counting;

/// The allocations of one key that changes another text, with 50 texts below the screen.
fn key_press(attributes: &str) -> usize {
    let mut source = String::from(
        r#"component App
  state n = 0
  action up
    n = n + 1
  view
    column height="4lh"
      button press=up aria-keyshortcuts="t"
        text `${n}`
      scroll flex=1
        column height="9lh"
"#,
    );
    for _ in 0..50 {
        source.push_str(&format!(
            "        text \"**a** `b` [c](https://example.org) *d*\" {attributes}\n"
        ));
    }
    let plan = contract::compile_terminal(&source).unwrap();
    let mut host = Host::boot(plan, "/", (), (), Mode::Fullscreen, 60, 4).unwrap();
    host.frame();
    let before = ALLOCATIONS.get();
    host.handle_key(Key::Char('t')).unwrap();
    let shown = host.frame().grid.cell(0, 0).text.clone();
    let made = ALLOCATIONS.get() - before;
    assert_eq!(shown, "1");
    made
}

#[test]
fn a_revision_reads_no_markdown_that_is_off_the_screen() {
    let (plain, markdown) = (key_press(""), key_press(r#"markup="markdown""#));
    // Each text can hold its source and what carries its `markup`.
    assert!(markdown <= plain + 50 * 6, "{markdown}, plain {plain}");
}

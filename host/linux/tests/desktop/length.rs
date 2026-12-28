//! `maxlength` in the native editors, in UTF-16 units (LLP 1172.015).
use super::*;
use gtk4::{Text, TextView};

/// A `kind` of field with the text `value` and room for five units.
fn limited(kind: &str, value: &str) -> Host {
    let source = format!(
        r#"component Draft
  state value = "{value}"
  action edit(next: string)
    value = next
  view
    {kind} value=value input=edit maxlength=5 aria-label="Draft" testId="draft" height=80
"#
    );
    Host::boot(contract::compile(&source).unwrap(), "/", (), (), (260, 160)).unwrap()
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_maxlength_cuts_what_a_person_inserts() {
    for kind in ["input", "textarea"] {
        let mut frames = replies(limited(kind, "ab"), [Action::End]);
        let is_field = |c: &&mut Control| c.kind == Kind::Field;
        let c = frames[0].controls.iter_mut().find(is_field).unwrap();
        let (tx, rx) = mpsc::channel();
        let (mut native, widget) = mounted_field(c, tx);
        native::Editors::default().register(&native);
        let window = Window::builder().child(&native.widget).build();
        window.present();
        widget.grab_focus();
        wait_for_editor_frame(&window);
        let edits = || {
            rx.try_iter()
                .filter_map(|a| match a {
                    Action::Edit(_, n, text) => Some((n, text)),
                    _ => None,
                })
                .collect::<Vec<_>>()
        };
        let read = || match widget.downcast_ref::<Text>() {
            Some(text) => text.text(),
            None => {
                let b = widget.downcast_ref::<TextView>().unwrap().buffer();
                let (a, z) = b.bounds();
                b.text(&a, &z, true)
            }
        };
        // The input method's commit is also how GTK types a key.
        let commit = |text: &str| {
            scroll::input_context(&widget)
                .unwrap()
                .emit_by_name::<()>("commit", &[&text]);
        };
        // The signal that GTK binds to a key.
        let key = |name: &str| widget.emit_by_name::<()>(name, &[]);
        let keys = widget
            .observe_controllers()
            .iter::<glib::Object>()
            .flatten()
            .filter_map(|c| c.downcast::<gtk4::EventControllerKey>().ok())
            .find(|k| {
                k.propagation_phase() == gtk4::PropagationPhase::Capture && k.im_context().is_none()
            })
            .unwrap();
        let undo = || {
            let (z, control) = (gtk4::gdk::Key::z, gtk4::gdk::ModifierType::CONTROL_MASK);
            keys.emit_by_name::<bool>("key-pressed", &[&z, &0u32, &control]);
        };
        let paste = |text: &str, kept: &str| {
            widget.clipboard().set_text(text);
            key("paste-clipboard");
            let deadline = std::time::Instant::now() + Duration::from_secs(5);
            let wake = glib::timeout_add_local_once(Duration::from_secs(5), || {});
            while read() != kept {
                assert!(
                    std::time::Instant::now() < deadline,
                    "{kind}: {} for {kept}",
                    read()
                );
                glib::MainContext::default().iteration(true);
            }
            wake.remove();
        };
        let caret = |at: i32| match widget.downcast_ref::<Text>() {
            Some(field) => field.set_position(at),
            None => {
                let b = widget.downcast_ref::<TextView>().unwrap().buffer();
                b.place_cursor(&b.iter_at_offset(at));
            }
        };
        caret(2);
        // Half of the emoji would fit.
        paste("cd🙂", "abcd");
        commit("é界");
        assert_eq!(read(), "abcdé", "{kind}");
        commit("x");
        assert_eq!(read(), "abcdé", "{kind}: a full field takes no key");
        assert_eq!(edits(), [(1, "abcd".into()), (2, "abcdé".into())], "{kind}");
        // GTK can take the paste and the key back in one step or in two.
        for _ in 0..2 {
            if read() != "ab" {
                undo();
            }
        }
        assert_eq!(read(), "ab", "{kind}: Undo takes back what was inserted");
        edits();

        // The app's own text may be longer. It can only become shorter.
        c.title = "🙂long text".into();
        native.apply(c, 99, &mut Default::default());
        assert_eq!(read(), "🙂long text", "{kind}");
        assert!(edits().is_empty(), "{kind}");
        caret(10);
        key("backspace");
        commit("z");
        assert_eq!(read(), "🙂long tex", "{kind}");
        undo();
        assert_eq!(
            read(),
            "🙂long text",
            "{kind}: Undo restores the app's text"
        );
        key("backspace");

        // Without a limit the same insertion is whole.
        c.meta.preferences.as_mut().unwrap().max_length = None;
        native.apply(c, 0, &mut Default::default());
        commit("z");
        assert_eq!(read(), "🙂long texz", "{kind}");
        window.close();
    }
}

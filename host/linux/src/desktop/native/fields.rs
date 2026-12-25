//! A field of text while a person edits it, and what the input method learns of it.
use super::*;

pub(super) fn field_state(field: &impl IsA<gtk4::Accessible>, c: &Control) -> bool {
    use gtk4::AccessibleInvalidState as Invalid;
    let prefs = c.meta.preferences.as_deref();
    let read_only = prefs.is_some_and(|p| p.read_only);
    let invalid = match prefs.and_then(|p| p.invalid.as_deref()) {
        None | Some("false" | "") => Invalid::False,
        Some("grammar") => Invalid::Grammar,
        Some("spelling") => Invalid::Spelling,
        Some(_) => Invalid::True,
    };
    field.update_state(&[State::Invalid(invalid)]);
    field.update_property(&[Property::ReadOnly(read_only)]);
    !read_only
}

pub(super) fn field_hints(
    meta: &exact_core_engine::TerminalNodeMeta,
) -> (InputPurpose, InputHints) {
    let p = meta.preferences.as_deref();
    let mode = p.and_then(|p| p.input_mode.as_deref());
    let purpose = if meta.secure {
        InputPurpose::Password
    } else {
        match mode {
            Some("email") => InputPurpose::Email,
            Some("url") => InputPurpose::Url,
            Some("numeric") => InputPurpose::Digits,
            Some("decimal") => InputPurpose::Number,
            Some("tel") => InputPurpose::Phone,
            _ => InputPurpose::FreeForm,
        }
    };
    let mut hints = match p.and_then(|p| p.capitalization.as_deref()) {
        Some("characters") => InputHints::UPPERCASE_CHARS,
        Some("words") => InputHints::UPPERCASE_WORDS,
        Some("sentences" | "on") => InputHints::UPPERCASE_SENTENCES,
        _ => InputHints::empty(),
    };
    if meta.secure || p.and_then(|p| p.completion.as_deref()) == Some("off") {
        hints = InputHints::PRIVATE | InputHints::NO_SPELLCHECK;
    } else if let Some(p) = p {
        let correct = p.autocorrect.as_deref();
        if p.text_replacement != Some(false)
            && correct != Some("off")
            && (p.completion.is_some() || correct == Some("on"))
        {
            hints |= InputHints::WORD_COMPLETION;
        }
        match p.spellcheck {
            Some(true) => hints |= InputHints::SPELLCHECK,
            Some(false) => hints |= InputHints::NO_SPELLCHECK,
            None => {}
        }
    }
    (purpose, hints)
}

pub(in crate::desktop) fn editor(w: &Widget) -> Option<TextView> {
    w.downcast_ref::<ScrolledWindow>()?.child()?.downcast().ok()
}

pub(super) struct FieldEdit {
    target: Target,
    serial: Rc<Cell<u64>>,
    input: Sender<Action>,
    pub(super) focus_serial: Cell<u64>,
    pub(super) advance: Cell<bool>,
    pub(super) sent: Cell<u64>,
    pub(super) marked: Cell<bool>,
    pub(super) settling: Cell<bool>,
    deferred: Cell<bool>,
    #[cfg(feature = "commands")]
    pub(super) selection: Cell<u64>,
}

impl FieldEdit {
    pub(super) fn new(target: Target, serial: Rc<Cell<u64>>, input: Sender<Action>) -> Rc<Self> {
        Rc::new(Self {
            target,
            serial,
            input,
            focus_serial: Cell::default(),
            advance: Cell::default(),
            sent: Cell::default(),
            marked: Cell::default(),
            settling: Cell::default(),
            deferred: Cell::default(),
            #[cfg(feature = "commands")]
            selection: Cell::default(),
        })
    }

    pub(super) fn observe(
        self: &Rc<Self>,
        input: Sender<Action>,
        field: &Widget,
        applying: Rc<Cell<bool>>,
    ) -> impl Fn(&str) + 'static {
        let area = field.downcast_ref::<TextView>().map(|v| v.downgrade());
        let preedit = scroll::watch_caret(field, applying);
        let weak = Rc::downgrade(self);
        move |text| {
            let Some(edit) = weak.upgrade() else { return };
            preedit(!text.is_empty());
            #[cfg(feature = "commands")]
            history::invalidate(&edit);
            let active = !text.is_empty();
            if edit.marked.replace(active) == active {
                return;
            }
            if active {
                if let Some(view) = area.as_ref().and_then(|v| v.upgrade()) {
                    view.queue_draw();
                }
                return;
            }
            if edit.settling.replace(true) {
                return;
            }
            // GTK can clear the preedit before delivering the committed text.
            // Let that edit enter the queue first. Never replay a saved string.
            let area = area.clone();
            let weak = weak.clone();
            let input = input.clone();
            glib::idle_add_local_once(move || {
                let Some(edit) = weak.upgrade() else { return };
                edit.settling.set(false);
                if let Some(view) = area.and_then(|v| v.upgrade()) {
                    view.queue_draw();
                }
                if !edit.marked.get() && edit.deferred.take() {
                    let _ = input.send(Action::RefreshField(edit.target));
                }
            });
        }
    }

    pub(super) fn changed(self: &Rc<Self>, applying: Rc<Cell<bool>>) -> impl Fn(String) + 'static {
        let weak = Rc::downgrade(self);
        move |text| {
            if !applying.get() {
                if let Some(edit) = weak.upgrade() {
                    edit.publish(text);
                }
            }
        }
    }

    pub(super) fn publish(&self, text: String) {
        let n = self.serial.get() + 1;
        self.serial.set(n);
        self.sent.set(n);
        self.deferred.set(false);
        let _ = self.input.send(Action::Edit(self.target, n, text));
    }

    pub(super) fn ready(&self, ack: u64, differs: impl FnOnce() -> bool) -> bool {
        if self.sent.get() > ack {
            return false;
        }
        if self.marked.get() || self.settling.get() {
            self.deferred.set(differs());
            return false;
        }
        true
    }
}

// A compositor can replace its keyboard without changing the focused
// editor. Only changes to the window's logical focus end an edit.
#[derive(Default)]
pub(in crate::desktop) struct Editors {
    pub(super) fields: RefCell<HashMap<Widget, std::rc::Weak<FieldEdit>>>,
    active: Cell<Option<(Target, u64)>>,
    serial: Cell<u64>,
}

impl Editors {
    pub fn register(&self, native: &Native) {
        if let Some(edit) = &native.edit {
            #[cfg(feature = "commands")]
            history::watch(native, edit);
            self.fields
                .borrow_mut()
                .insert(native.widget.clone(), Rc::downgrade(edit));
        }
    }

    pub(super) fn focused(&self, window: &Window) -> Option<Rc<FieldEdit>> {
        let mut widget = gtk4::prelude::GtkWindowExt::focus(window)?;
        let fields = self.fields.borrow();
        loop {
            if let Some(field) = fields.get(&widget) {
                return field.upgrade();
            }
            widget = widget.parent()?;
        }
    }

    pub fn composing(&self, window: &Window) -> bool {
        self.focused(window)
            .is_some_and(|edit| edit.marked.get() || edit.settling.get())
    }

    pub fn watch(window: &Window, input: Sender<Action>) -> Rc<Self> {
        let editors = Rc::new(Self::default());
        // The first Tab after a click can move focus on press and show
        // the keyboard indicator only on release.
        let weak = Rc::downgrade(&editors);
        let changed = move |window: &Window| {
            let Some(editors) = weak.upgrade() else {
                return;
            };
            let focused = editors.focused(window);
            let next = focused.as_ref().map(|edit| edit.target);
            if next.is_none() && window.gets_focus_visible() {
                scroll::reveal_keyboard_focus(window);
            }
            if editors.active.get().map(|(t, _)| t) == next {
                return;
            }
            if let Some((target, n)) = editors.active.take() {
                let _ = input.send(Action::Editor(target, n, false));
            }
            if let Some(field) = focused {
                let target = field.target;
                let n = editors.serial.get() + 1;
                field.focus_serial.set(n);
                editors.serial.set(n);
                editors.active.set(Some((target, n)));
                let _ = input.send(Action::Editor(target, n, true));
            }
        };
        window.connect_focus_widget_notify(changed.clone());
        window.connect_focus_visible_notify(changed);
        editors
    }

    pub fn owns(&self, field: crate::host::Editor) -> bool {
        self.active.get().is_some_and(|(t, n)| {
            t.node == field.node && t.generation == field.generation && n == field.serial
        })
    }
}

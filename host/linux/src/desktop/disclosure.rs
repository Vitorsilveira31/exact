//! What a closed `details` leaves to its window: the focus and the editors in its content, and
//! the keys and clicks of its summary.
use super::*;
use exact_scene::{state, Authored, Snapshot};
use gtk4::{PropagationPhase, PropagationPhase::Capture};

/// Each node in the content of a closed disclosure, with the button that opens it again: the
/// one right before the content. Of sections that close together, only the outermost still shows
/// its button.
pub(super) fn folded(scene: &Snapshot) -> HashMap<u32, u32> {
    let mut out = HashMap::new();
    let hidden = |node| {
        std::iter::successors(Some(node), |&n| scene.parent(n)).any(|n| scene.display_none(n))
    };
    for (row, _) in scene.rows::<Authored>().values() {
        if row.state & state::COLLAPSED == 0 || hidden(row.node) {
            continue;
        }
        let siblings = scene.parent(row.node).and_then(|p| scene.item(p));
        let mut content = siblings
            .into_iter()
            .flat_map(|p| p.children.iter().skip_while(|&&n| n != row.node).skip(1));
        let Some(&content) = content.next().filter(|&&n| scene.display_none(n)) else {
            continue;
        };
        let mut rest = vec![content];
        while let Some(node) = rest.pop() {
            out.insert(node, row.node);
            rest.extend(scene.item(node).into_iter().flat_map(|i| &i.children));
        }
    }
    out
}

/// The anchor and the cursor of an editor, or `None` for a line without a selection.
fn ends(field: &Widget) -> Option<(i32, i32)> {
    if let Some(view) = native::editor(field) {
        let b = view.buffer();
        let anchor = b.iter_at_mark(&b.selection_bound()).offset();
        return Some((anchor, b.cursor_position()));
    }
    let line = field.downcast_ref::<Entry>()?.delegate();
    let line = line.and_downcast::<gtk4::Text>()?;
    // `position` is the end of a selection. The cursor is the end that is not the anchor.
    let ((start, end), anchor) = (line.selection_bounds()?, line.selection_bound());
    Some((anchor, start + end - anchor))
}

fn select(field: &Widget, (anchor, cursor): (i32, i32)) {
    if let Some(view) = native::editor(field) {
        let b = view.buffer();
        b.select_range(&b.iter_at_offset(cursor), &b.iter_at_offset(anchor));
    } else if let Some(line) = field.downcast_ref::<Entry>().and_then(|e| e.delegate()) {
        line.select_region(anchor, cursor);
    }
}

/// What the `editors` of the window have selected before some of them leave it, for `reselect`.
/// GTK drops the selection of an editor that leaves. A detached editor takes it back without
/// claiming PRIMARY.
pub(super) fn selections<'a>(
    editors: impl Iterator<Item = &'a Native>,
) -> Vec<(Widget, (i32, i32))> {
    let fields = editors.filter(|n| n.holds_text()).map(|n| &n.widget);
    let held: Vec<_> = fields
        .filter_map(|field| Some((field.clone(), ends(field)?)))
        .collect();
    // An editor that leaves the window gives up PRIMARY if it has it. On X11 the news arrives
    // later and would clear the restored selection. Without a release there is no such news.
    // GTK does not say which editor has PRIMARY. One that stays selects again and so claims it.
    if let Some((field, _)) = held.iter().find(|(_, (a, z))| a != z) {
        let primary = field.primary_clipboard();
        let of_editor = |c: gdk::ContentProvider| c.type_().name().starts_with("GtkText");
        if primary.content().is_some_and(of_editor) {
            let nothing = gdk::ContentProvider::new_union(&[]);
            let _ = primary.set_content(Some(&nothing));
        }
    }
    held
}

pub(super) fn reselect(held: Vec<(Widget, (i32, i32))>) {
    for (field, at) in held {
        if ends(&field) != Some(at) {
            select(&field, at);
        }
    }
}

/// GTK clicks a button again and again while its key is held, which would open and close a
/// section by turns.
pub(super) fn press_once(button: &Widget) {
    let held = Rc::new(Cell::new(false));
    let keys = gtk4::EventControllerKey::new();
    keys.set_propagation_phase(Capture);
    let down = held.clone();
    keys.connect_key_pressed(move |keys, key, _, _| {
        use gdk::Key;
        let presses = matches!(
            key,
            Key::space | Key::KP_Space | Key::Return | Key::ISO_Enter | Key::KP_Enter
        );
        // A field in the summary repeats its own keys.
        let own = keys.widget().is_some_and(|w| w.is_focus());
        if presses && own && down.replace(true) {
            glib::Propagation::Stop
        } else {
            glib::Propagation::Proceed
        }
    });
    let up = held.clone();
    keys.connect_key_released(move |_, _, _, _| up.set(false));
    button.add_controller(keys);
    let focus = gtk4::EventControllerFocus::new();
    focus.connect_leave(move |_| held.set(false));
    button.add_controller(focus);
}

/// Let a control inside a button take its own clicks. A GTK button claims a click before its
/// children see it.
pub(super) fn yield_clicks(control: &Widget, kind: Kind) {
    use Kind::*;
    let clickable = matches!(
        kind,
        Button
            | Pressable
            | Field
            | Checkbox
            | Switch
            | Range
            | Select
            | Date
            | Time
            | File
            | Color
    );
    if !clickable {
        return;
    }
    let outer = control
        .parent()
        .and_then(|w| w.ancestor(gtk4::Button::static_type()));
    let Some(button) = outer.and_downcast::<gtk4::Button>() else {
        return;
    };
    let Some(content) = button.child().filter(|c| !c.can_target()) else {
        return;
    };
    content.set_can_target(true);
    let controllers = button.observe_controllers();
    let clicks = controllers.iter::<glib::Object>().flatten();
    for click in clicks.filter_map(|c| c.downcast::<gtk4::GestureClick>().ok()) {
        if click.propagation_phase() == Capture {
            click.set_propagation_phase(PropagationPhase::Bubble);
        }
    }
}

#[cfg(all(test, feature = "commands"))]
#[path = "disclosure_tests.rs"]
mod tests;

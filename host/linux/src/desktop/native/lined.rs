//! A grouped row, which draws the line at its foot over what it holds. Only such a row keeps a
//! line. The other boxes and buttons are a [`Group`] and a [`Pressable`].
use super::*;
use worker::lines::Line;

glib::wrapper! {
    pub(super) struct Row(ObjectSubclass<RowData>)
        @extends Group, Fixed, Widget,
        @implements gtk4::Accessible, gtk4::Buildable, gtk4::ConstraintTarget;
}

// `Fixed` keeps the layout manager that its class gives it, so a row that fades has a class.
glib::wrapper! {
    pub(super) struct FadingRow(ObjectSubclass<FadingRowData>)
        @extends Row, Group, Fixed, Widget,
        @implements gtk4::Accessible, gtk4::Buildable, gtk4::ConstraintTarget;
}

glib::wrapper! {
    pub(super) struct Press(ObjectSubclass<PressData>)
        @extends Pressable, Button, Widget,
        @implements gtk4::Accessible, gtk4::Buildable, gtk4::ConstraintTarget, gtk4::Actionable;
}

#[derive(Default)]
pub(super) struct RowData(Cell<Option<Line>>);

#[derive(Default)]
pub(super) struct FadingRowData;

#[derive(Default)]
pub(super) struct PressData(Cell<Option<Line>>);

#[glib::object_subclass]
impl ObjectSubclass for RowData {
    const NAME: &'static str = "ExactDesktopRow";
    type Type = Row;
    type ParentType = Group;
}

#[glib::object_subclass]
impl ObjectSubclass for FadingRowData {
    const NAME: &'static str = "ExactDesktopFadingRow";
    type Type = FadingRow;
    type ParentType = Row;

    fn class_init(class: &mut Self::Class) {
        class.set_layout_manager_type::<fading::Contents>();
    }
}

#[glib::object_subclass]
impl ObjectSubclass for PressData {
    const NAME: &'static str = "ExactDesktopRowPress";
    type Type = Press;
    type ParentType = Pressable;
}

impl ObjectImpl for RowData {}
impl FixedImpl for RowData {}
impl WidgetImpl for RowData {
    fn snapshot(&self, frame: &gtk4::Snapshot) {
        self.parent_snapshot(frame);
        draw(self.obj().upcast_ref(), frame, self.0.get());
    }
}

// SAFETY: A row has no class structure of its own, so its subclass inherits only that of `Fixed`.
unsafe impl IsSubclassable<FadingRowData> for Row {}
impl ObjectImpl for FadingRowData {}
impl WidgetImpl for FadingRowData {}
impl FixedImpl for FadingRowData {}

impl ObjectImpl for PressData {}
impl ButtonImpl for PressData {}
impl WidgetImpl for PressData {
    fn snapshot(&self, frame: &gtk4::Snapshot) {
        self.parent_snapshot(frame);
        draw(self.obj().upcast_ref(), frame, self.0.get());
    }
}

fn draw(w: &Widget, frame: &gtk4::Snapshot, line: Option<Line>) {
    if let Some(line) = line {
        raster::fill(frame, line.rect(w.width(), w.height()), line.colour);
    }
}

/// A new row. One that `fades` keeps the size of its box.
pub(super) fn row(fades: bool) -> Widget {
    if fades {
        glib::Object::new::<FadingRow>().upcast()
    } else {
        glib::Object::new::<Row>().upcast()
    }
}

/// Whether a box or a button can stay the widget of a control that is a `row` or is not.
pub(super) fn fits(w: &Widget, row: bool) -> bool {
    !(w.is::<Group>() || w.is::<Pressable>()) || row == (w.is::<Row>() || w.is::<Press>())
}

pub(super) fn set(w: &Widget, line: Option<Line>) {
    let row = w.downcast_ref::<Row>().map(|w| &w.imp().0);
    let press = || w.downcast_ref::<Press>().map(|w| &w.imp().0);
    if row
        .or_else(press)
        .is_some_and(|held| held.replace(line) != line)
    {
        w.queue_draw();
    }
}

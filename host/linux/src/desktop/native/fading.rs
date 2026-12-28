//! A box that fades with its contents, at exactly the size of the box.
use super::*;

// A `Fixed` grows around a child that sticks out, and would take the background and the clip
// of the box along.
glib::wrapper! {
    pub(super) struct Fading(ObjectSubclass<FadingData>)
        @extends Group, Fixed, Widget,
        @implements gtk4::Accessible, gtk4::Buildable, gtk4::ConstraintTarget;
}

/// Whether `w` keeps the size of its box around a child that sticks out.
pub(super) fn fades(w: &Widget) -> bool {
    w.is::<Fading>() || w.is::<lined::FadingRow>()
}

#[derive(Default)]
pub(super) struct FadingData;

#[glib::object_subclass]
impl ObjectSubclass for FadingData {
    const NAME: &'static str = "ExactDesktopFading";
    type Type = Fading;
    type ParentType = Group;

    fn class_init(class: &mut Self::Class) {
        class.set_layout_manager_type::<Contents>();
    }
}

impl ObjectImpl for FadingData {}
impl WidgetImpl for FadingData {}
impl FixedImpl for FadingData {}

// `Fixed` keeps the place of each child in a `FixedLayoutChild` of its layout manager.
glib::wrapper! {
    pub(super) struct Contents(ObjectSubclass<ContentsLayout>) @extends gtk4::LayoutManager;
}

#[derive(Default)]
pub(super) struct ContentsLayout;

#[glib::object_subclass]
impl ObjectSubclass for ContentsLayout {
    const NAME: &'static str = "ExactDesktopContents";
    type Type = Contents;
    type ParentType = gtk4::LayoutManager;
}

impl ObjectImpl for ContentsLayout {}
impl LayoutManagerImpl for ContentsLayout {
    fn layout_child_type() -> Option<glib::Type> {
        Some(gtk4::FixedLayoutChild::static_type())
    }

    fn request_mode(&self, _: &Widget) -> gtk4::SizeRequestMode {
        gtk4::SizeRequestMode::ConstantSize
    }

    // The size request of the widget holds the size of the box.
    fn measure(&self, _: &Widget, _: gtk4::Orientation, _: i32) -> (i32, i32, i32, i32) {
        (0, 0, -1, -1)
    }

    fn allocate(&self, group: &Widget, _: i32, _: i32, _: i32) {
        let layout = self.obj();
        let mut next = group.first_child();
        while let Some(child) = next {
            next = child.next_sibling();
            if !child.should_layout() {
                continue;
            }
            let size = child.preferred_size().0;
            let place = layout.layout_child(&child);
            let place = place.downcast::<gtk4::FixedLayoutChild>().unwrap();
            child.allocate(size.width(), size.height(), -1, place.transform());
        }
    }
}

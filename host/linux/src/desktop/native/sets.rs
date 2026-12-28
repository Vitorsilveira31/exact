//! The place of an element in an app's own list, tree or grid (LLP 1172.015 E2).
use super::*;
use exact_core_engine::WidgetFacts;
use gtk4::accessible::Relation;
use gtk4::{AccessibleProperty, AccessibleRelation};

/// GTK keeps a relation until it is reset, so this compares with what the widget had.
///
/// The GTK releases up to 4.20 pass only the two states to AT-SPI.
pub(super) fn apply(w: &Widget, held: &mut Option<Box<WidgetFacts>>, next: Option<&WidgetFacts>) {
    if held.as_deref() == next {
        return;
    }
    let old = held.take().unwrap_or_default();
    *held = next.cloned().map(Box::new);
    let new = next.cloned().unwrap_or_default();
    type Number = (
        AccessibleRelation,
        fn(i32) -> Relation<'static>,
        Option<i32>,
        Option<i32>,
    );
    let place = |n: i32| (n > 0).then_some(n);
    use AccessibleRelation as Kind;
    let numbers: [Number; 6] = [
        (
            Kind::PosInSet,
            Relation::PosInSet,
            place(old.position),
            place(new.position),
        ),
        (Kind::SetSize, Relation::SetSize, old.size, new.size),
        (Kind::RowCount, Relation::RowCount, old.rows, new.rows),
        (Kind::ColCount, Relation::ColCount, old.columns, new.columns),
        (
            Kind::RowIndex,
            Relation::RowIndex,
            place(old.row),
            place(new.row),
        ),
        (
            Kind::ColIndex,
            Relation::ColIndex,
            place(old.column),
            place(new.column),
        ),
    ];
    for (kind, relation, old, new) in numbers {
        match new {
            Some(number) => w.update_relation(&[relation(number)]),
            None if old.is_some() => w.reset_relation(kind),
            None => {}
        }
    }
    match new.multiselectable {
        Some(on) => w.update_property(&[Property::MultiSelectable(on)]),
        None => w.reset_property(AccessibleProperty::MultiSelectable),
    }
    match new.read_only {
        Some(on) => w.update_property(&[Property::ReadOnly(on)]),
        None => w.reset_property(AccessibleProperty::ReadOnly),
    }
    match &new.role_description {
        Some(name) => w.update_property(&[Property::RoleDescription(name)]),
        None => w.reset_property(AccessibleProperty::RoleDescription),
    }
}

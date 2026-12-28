//! The lists that `aria-details` names, as a relation to their widgets (LLP 1114.008).
use super::*;
use exact_scene::{state, Authored};
use gtk4::{accessible::Relation, Accessible, AccessibleRelation};

/// Each shown element that has details, with the lists that a screen reader reaches.
pub(super) type Details = Vec<(Target, Vec<Target>)>;

/// Read the details of the elements in `controls`. A merged element keeps its list out of its
/// name, and lowering hides that list. Here a screen reader follows the relation to the list, so
/// this shows the list to it again.
pub(super) fn read(surface: &backend::Surface<'_>, controls: &mut [Control]) -> Details {
    let shown = controls.iter().map(|c| c.target.node);
    let named = surface.view.companion.details(surface.engine, shown);
    let places: HashMap<_, _> = (controls.iter().enumerate())
        .filter(|_| !named.is_empty())
        .map(|(at, c)| (c.target.node, at))
        .collect();
    let mut details = Details::new();
    for (owner, lists) in named {
        let Some(&owner) = places.get(&owner) else {
            continue;
        };
        let lists = lists.iter().filter_map(|list| places.get(list).copied());
        let lists: Vec<_> = lists
            .filter(|&list| {
                uncover(surface.view.snapshot, controls, owner, list);
                !controls[list].hidden
            })
            .collect();
        if !lists.is_empty() {
            let lists = lists.into_iter().map(|list| controls[list].target);
            details.push((controls[owner].target, lists.collect()));
        }
    }
    details
}

/// Show a screen reader the list inside its merged element, except what the app hides in it.
/// Lowering can also hide a box around the list, when that box has a name, so this shows a list
/// in a hidden box too.
fn uncover(scene: &exact_scene::Snapshot, controls: &mut [Control], owner: usize, list: usize) {
    let (concealed, owner) = (controls[owner].hidden, controls[owner].target.node);
    let root = controls[list].target.node;
    let up = |node| std::iter::successors(Some(node), |&n| scene.parent(n));
    if !up(root).any(|node| node == owner) {
        return;
    }
    let hides = |node| {
        let row = scene.row::<Authored>(node);
        row.is_some_and(|(row, _)| row.state & state::HIDDEN != 0)
    };
    for c in &mut controls[list..] {
        let node = c.target.node;
        if up(node).any(|node| node == root) {
            // A picture without a name is decoration, but not on a button.
            let button = matches!(c.kind, Kind::Pressable | Kind::Button);
            let picture = c.graphic.is_some() || c.photo.is_some();
            let decoration = picture && !button && c.name.is_empty();
            let mut inside = up(node).take_while(|&node| node != root);
            c.hidden = concealed || decoration || inside.any(hides);
        }
    }
}

/// Point each element at the widgets of its lists. GTK keeps a relation until it is reset.
pub(super) fn relate(held: &mut Details, next: Details, widgets: &Widgets) {
    for (owner, _) in held.iter() {
        let left = next.iter().all(|(target, _)| target != owner);
        if let Some(native) = widgets.get(owner).filter(|_| left) {
            native.widget.reset_relation(AccessibleRelation::Details);
        }
    }
    for (owner, lists) in &next {
        let lists = lists.iter().filter_map(|list| widgets.get(list));
        let lists: Vec<&Accessible> = lists.map(|native| native.widget.upcast_ref()).collect();
        if let Some(native) = widgets.get(owner) {
            native.widget.update_relation(&[Relation::Details(&lists)]);
        }
    }
    *held = next;
}

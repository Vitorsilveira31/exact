//! The offers for which a compound button's anonymous label can be laid out.
#[cfg(exact_core_no_std)]
#[allow(unused_imports)]
use crate::no_std_prelude::*;
use exact_layout::*;

/// Refuse label contexts whose intrinsic or fragmentation offer cannot be resolved.
pub fn check_button_contents(tree: &dyn LayoutTree, owner: NodeKey) -> Result<(), LayoutRefusal> {
    check(tree, owner, false, |node| tree.style(node))
}

/// [`check_button_contents`] for a driver whose text the block solver lays out. A label is
/// then an ordinary box, so only a fragmented one is refused.
pub(crate) fn check_button_contents_with_inline_labels(
    tree: &dyn LayoutTree,
    owner: NodeKey,
) -> Result<(), LayoutRefusal> {
    check(tree, owner, true, |node| tree.style(node))
}

fn check<'a>(
    tree: &'a dyn LayoutTree,
    owner: NodeKey,
    inline_labels: bool,
    mut read: impl FnMut(NodeKey) -> &'a BoxStyle,
) -> Result<(), LayoutRefusal> {
    let button = read(owner);
    let items = |s: &BoxStyle| matches!(s.display, Display::Flex | Display::Grid);
    let children = tree.children(owner);
    if children.is_empty() && !button.establishes_columns() {
        return Ok(());
    }
    // An atomic non-inline child without layout text has no label context to resolve.
    let mut sole = None;
    if let &[node] = children {
        if !button.establishes_columns()
            && tree.children(node).is_empty()
            && tree.text(node).is_empty()
        {
            let style = read(node);
            if !crate::is_inline(style) {
                return Ok(());
            }
            sole = Some(style);
        }
    }
    let parent = tree.parent(owner);
    let mut columns = false;
    let mut parent_item = false;
    let mut scrolling_item = false;
    let mut outer_button = None;
    for node in core::iter::successors(parent, |&n| tree.parent(n)) {
        let s = read(node);
        columns |= s.establishes_columns();
        if Some(node) == parent {
            parent_item = items(s);
            scrolling_item = parent_item
                && s.is_scroll_container()
                && s.size[1].is_percentage()
                && button.size == [LengthValue::Auto; 2];
        }
        if s.leaf_sizing == LeafSizing::Button && outer_button.is_none() {
            outer_button = Some(
                s.size[1].is_percentage()
                    || matches!(s.position, Position::Absolute | Position::Fixed),
            );
        }
    }
    if button.establishes_columns() && (columns || parent_item) {
        return Err(LayoutRefusal::UnsupportedFragmentation(
            "column button in a flex, grid or fragmented flow",
        ));
    }
    if children.is_empty() {
        return Ok(());
    }
    let in_flow = |s: &BoxStyle| matches!(s.position, Position::Static | Position::Relative);
    let fixed = in_flow(button)
        && !button.is_scroll_container()
        && matches!(button.size, [LengthValue::Px(_), LengthValue::Px(_)]);
    let mut stack = Vec::new();
    let mut root = (
        owner,
        0,
        !outer_button.unwrap_or(false) && !scrolling_item,
        columns || button.establishes_columns(),
    );
    loop {
        let (parent, index, compound, fragmented) = stack.last_mut().unwrap_or(&mut root);
        let Some(&node) = tree.children(*parent).get(*index) else {
            if stack.pop().is_none() {
                break;
            }
            continue;
        };
        *index += 1;
        let style = sole.take().unwrap_or_else(|| read(node));
        if style.display == Display::None || style.leaf_sizing == LeafSizing::Button {
            continue;
        }
        let direct = *parent == owner;
        let auto = style.size == [LengthValue::Auto; 2];
        if (!tree.text(node).is_empty() || crate::is_inline(style))
            && (*fragmented
                || !inline_labels
                    && (!*compound && !(direct && style.display == Display::Block && auto)
                        || !(style.display == Display::Block
                            || items(style)
                                && !button.is_scroll_container()
                                && !(direct && button.size[1].is_percentage()))
                        || !in_flow(style)
                        || !(auto
                            || fixed
                                && style
                                    .size
                                    .iter()
                                    .all(|s| matches!(s, LengthValue::Px(_) | LengthValue::Auto)))
                        || tree.paragraph_limit(node).is_some()))
        {
            return Err(LayoutRefusal::UnsupportedFragmentation(
                "button label in a nested formatting context",
            ));
        }
        if tree.children(node).is_empty() {
            continue;
        }
        let next = (
            node,
            0,
            *compound && !style.is_scroll_container(),
            *fragmented || style.establishes_columns(),
        );
        stack.push(next);
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn label_scope_reads_each_ancestor_and_descendant_once() {
        for n in [8, 64] {
            let mut tree = SimpleTree::default();
            let style = BoxStyle {
                display: Display::Block,
                ..Default::default()
            };
            let mut parent = None;
            for _ in 0..n {
                parent = Some(tree.insert(parent, style.clone()));
            }
            let mut button = style.clone();
            crate::configure_button_content(&mut button).unwrap();
            let owner = tree.insert(parent, button);
            let mut read_count = 0;
            let mut validate = |tree: &SimpleTree, repeated: bool| {
                read_count = 0;
                let started = std::time::Instant::now();
                for _ in 0..=usize::from(repeated) {
                    check(tree, owner, false, |node| {
                        read_count += 1;
                        tree.style(node)
                    })
                    .unwrap();
                }
                eprintln!(
                    "{n} ancestors, {} children: {read_count} style reads in {:?}",
                    tree.children(owner).len(),
                    started.elapsed()
                );
                read_count
            };
            assert_eq!(validate(&tree, false), 1);
            let label = tree.insert(Some(owner), style.clone());
            assert_eq!(validate(&tree, false), 2);
            tree.set_text(label, "caption".into());
            assert_eq!(validate(&tree, false), n + 2);
            for _ in 1..n {
                tree.insert(Some(owner), style.clone());
            }
            let bound = 1 + 2 * n;
            assert_eq!(validate(&tree, false), bound);
            assert!(validate(&tree, true) > bound);
        }
    }
}

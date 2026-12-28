//! Owner variables travel as authored substitution text. The ordinary length
//! grammar checks the expression after each variable has a typed binding.
use super::{env, parse, EnvTerm, Node, Refused};

pub(crate) fn substitutes(text: &str) -> Result<bool, Refused> {
    let node = expression(text, true);
    let bare = |n: &Node| {
        let container = env::InlineInset::Container;
        matches!(n, Node::Env(EnvTerm::Inline(inset, _, None)) if *inset == container)
    };
    if node.as_ref().is_some_and(|n| n.any(&bare)) {
        return Err(Refused::Comparison(CONTAINER));
    }
    Ok(parse::substitutes(text)? || node.is_some())
}

const CONTAINER: &str = "`var(--exact-container-margins-inset-*)` needs a fallback in px, such as 16px: only iOS reports these margins";

pub(super) fn expression(text: &str, bind_keyboard: bool) -> Option<Node> {
    if !text.contains(env::KEYBOARD_BOTTOM)
        && !env::reads_bar_inset(text)
        && !env::reads_local_region(text)
        && !env::reads_optional_insets(text)
        && !text.contains(env::LOCAL_PREFIX)
    {
        return None;
    }
    if !parse::names_math(text) {
        return None;
    }
    parse::owner_tree(text, bind_keyboard)
}

//! The scripts' test for an `inert` part, which stops at an open modal dialog.
use std::borrow::Cow;

/// How a script finds that an `inert` part holds a control. An open modal dialog escapes the
/// `inert` of its ancestors, but not its own
/// (https://html.spec.whatwg.org/multipage/interaction.html#modal-dialogs-and-inert-subtrees).
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash)]
pub(crate) enum Inert {
    /// No dialog of the page stands in a part that the app or the page around it can make inert.
    #[default]
    Ancestors,
    /// One can. The selector finds a covered route page, which also blocks the dialogs in it.
    Modal(Option<&'static str>),
}

impl Inert {
    /// The expression that is true where `inert` blocks `node`.
    pub(crate) fn blocks(self, node: &str) -> String {
        let nearest = format!("{node}.closest('[inert],dialog:modal')?.matches('[inert]')");
        match self {
            Self::Ancestors => self.closest(node, "[inert]"),
            Self::Modal(None) => nearest,
            Self::Modal(Some(covered)) => format!("({nearest}||{node}.closest('{covered}'))"),
        }
    }

    /// `node.closest(selector)` as a condition, for a list of selectors that names `[inert]`.
    pub(crate) fn closest(self, node: &str, selector: &str) -> String {
        if self == Self::Ancestors {
            return format!("{node}.closest('{selector}')");
        }
        if selector == "[inert]" {
            return self.blocks(node);
        }
        let others = selector.replace("[inert],", "").replace(",[inert]", "");
        format!("({node}.closest('{others}')||{})", self.blocks(node))
    }

    /// `script` with this rule in each `closest` whose selector names `[inert]`.
    pub(crate) fn guard(self, script: &str) -> Cow<'_, str> {
        const CALL: &str = ".closest(";
        if self == Self::Ancestors {
            return script.into();
        }
        let mut out = String::with_capacity(script.len());
        let mut copied = 0;
        for (at, _) in script.match_indices(CALL) {
            let open = at + CALL.len();
            let quoted = script[open..]
                .chars()
                .next()
                .filter(|quote| matches!(quote, '\'' | '"'))
                .and_then(|quote| script[open + 1..].split_once(quote));
            let Some((selector, _)) = quoted.filter(|(text, _)| text.contains("[inert]")) else {
                continue;
            };
            let word = |c: char| c.is_ascii_alphanumeric() || matches!(c, '_' | '$' | '.');
            let start = script[..at].trim_end_matches(word).len();
            out.push_str(&script[copied..start]);
            out.push_str(&self.closest(&script[start..at], selector));
            // The quotes and the closing parenthesis.
            copied = open + selector.len() + 3;
        }
        out.push_str(&script[copied..]);
        out.into()
    }

    /// The expression that is true where control `n` cannot act.
    pub(crate) fn closes(self, disabled: bool) -> String {
        match (self, disabled) {
            (Self::Ancestors, true) => "n.matches(':disabled,[inert],[inert] *')".into(),
            (Self::Ancestors, false) => "n.matches('[inert],[inert] *')".into(),
            (_, true) => format!("(n.matches(':disabled')||{})", self.blocks("n")),
            (_, false) => self.blocks("n"),
        }
    }
}

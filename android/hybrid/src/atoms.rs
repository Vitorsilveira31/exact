//! Send the runs of each Markdown text, and its pills, to the canvas (LLP 1045.000).

use crate::schemed_rows::{encode, Changes};
use exact_scene::MarkdownRuns;
use std::borrow::Cow;

impl crate::Session {
    pub(crate) fn encode_atom_tail(&mut self, buf: &mut Vec<u8>, changes: &Changes<'_>) {
        encode::<MarkdownRuns>(
            buf,
            *b"ATOM",
            &self.snapshot,
            &mut self.atom_schemes,
            changes,
            #[cfg(exact_inline_atoms)]
            |wire| Cow::Owned(with_symbol_paths(wire)),
            #[cfg(not(exact_inline_atoms))]
            |wire| Cow::Borrowed(wire),
        );
    }
}

/// Put each symbol's paths in the place of its name. An icon's kind follows the room's closing
/// quote, and a quote inside a JSON string is escaped, so nothing else reads `",2,"`.
#[cfg(exact_inline_atoms)]
fn with_symbol_paths(wire: &str) -> String {
    const SYMBOL: &str = "\",2,\"";
    let mut parts = wire.split(SYMBOL);
    let mut out = parts.next().unwrap_or_default().to_owned();
    for part in parts {
        let (name, rest) = part.split_once('"').unwrap_or((part, ""));
        out.push_str(SYMBOL);
        out.push_str(&crate::symbols::encode_symbol(name).unwrap_or_default());
        out.push('"');
        out.push_str(rest);
    }
    out
}

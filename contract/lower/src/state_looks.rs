//! The looks a host tracks for `:hover`, `:focus-visible` and `:has(:active)` (LLP 1121 D8).

use super::*;
use crate::class::omitted_style_rows;
use contract_syntax::Span;
use std::collections::BTreeSet;

/// The rows of each state, their origins for the map, and the rows left out of an inheriting node.
pub(super) struct StateLooks {
    pub(super) rows: Vec<(u8, Vec<BindingsRow>)>,
    pub(super) sites: Vec<(&'static str, Vec<(StyleId, Origin)>)>,
    pub(super) omissions: Vec<(StyleId, Span, String)>,
}

impl Lowerer<'_> {
    /// Lowers each row as the node's own literal rows are. `class` is the label of the node's
    /// class and the places of its rows.
    #[allow(clippy::too_many_arguments)]
    pub(super) fn state_looks(
        &mut self,
        tag: &str,
        looks: &[(String, Vec<Attr>)],
        class: Option<(&str, &BTreeSet<Span>)>,
        scope: &Scope,
        locals: u16,
        font: &[FontUse],
    ) -> Result<StateLooks, LowerError> {
        let capture_omissions = self
            .sites
            .as_ref()
            .is_some_and(|sites| sites.capture_omissions);
        let (mut look_rows, mut look_sites, mut look_omissions) =
            (Vec::new(), Vec::new(), Vec::new());
        for (state, attrs) in looks {
            let mut bindings = Vec::new();
            // Each row's origin, for the map: its part's place, the class's
            // (by its span, as a base row's: a rewrite moves rows across
            // `class_len`, never their spans) or the node's.
            let mut origins = Vec::new();
            let (named, kind) = match state.as_str() {
                "hover" => ("hover", 1),
                "focus-visible" => ("focus-visible", 2),
                "has(:active)" => ("has(:active)", 3),
                _ => unreachable!("host state"),
            };
            for a in attrs {
                if capture_omissions && self.inherited_attr(a) {
                    look_omissions.extend(omitted_style_rows(a));
                }
                let (mut handlers, mut surface) = (Vec::new(), None);
                self.attr(
                    tag,
                    None,
                    (a, attrs),
                    scope,
                    locals,
                    &mut bindings,
                    &mut handlers,
                    &mut surface,
                    None,
                    font,
                )?;
                if self.sites.is_none() {
                    continue;
                }
                let of = match class {
                    Some((label, spans)) if spans.contains(&a.span) => {
                        Origin::Class(label.to_owned(), None)
                    }
                    _ => Origin::Own(None),
                };
                origins.resize(
                    bindings.len(),
                    Origin::State {
                        of: Box::new(of),
                        state: named,
                        span: a.span,
                    },
                );
            }
            if bindings.is_empty() {
                continue;
            }
            if self.sites.is_some() {
                look_sites.push((named, sites::style_rows(&bindings, &origins)));
            }
            look_rows.push((kind, bindings));
        }
        Ok(StateLooks {
            rows: look_rows,
            sites: look_sites,
            omissions: look_omissions,
        })
    }
}

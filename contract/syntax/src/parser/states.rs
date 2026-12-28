//! A state part (LLP 1121 D8, stage 8 A): `:active`, `:hover`,
//! `:focus-visible`, `:disabled`, `:destructive` or `:checked` on its own line, then an
//! indented block of the state's rows, in a `style` (literal) or under a
//! node (computed, as its own attributes are). Each row is carried as an
//! attribute named for the state and the property (`:disabled
//! background-color`, [`state_attr`]), so a class's and the node's merge as
//! any row does; which rows a state takes, and on which nodes, is the
//! lowering's. An element's block can name a child by its `id` and give that
//! child rows of its own (`#dot:`), carried with the name (`:hover #dot
//! opacity`).

use super::*;
use crate::state::{child_of, state_attr, STATES};

impl Parser<'_> {
    pub(super) fn check_property_owner(name: &str, span: Span, owner: &str) -> R<()> {
        // The four local inset overrides are typed style rows (LLP 1123 D9).
        let inset = name.strip_prefix("--exact-safe-area-inset-");
        if name.starts_with("--") && !matches!(inset, Some("top" | "right" | "bottom" | "left")) {
            return Err(SyntaxError {
                id: "syntax-expected-attr",
                message: format!("`{name}` cannot be declared in {owner}. Write it on the element and choose its value there"),
                span,
            });
        }
        Ok(())
    }

    /// Whether the line starts a state part: `:` and a name (`::` is a part).
    pub(super) fn at_state(&self) -> bool {
        matches!(
            (self.peek_kind(), self.peek2()),
            (TokenKind::Punct(":"), TokenKind::Ident(_))
        )
    }

    pub(super) fn state_name(&mut self) -> R<(String, Span)> {
        let (name, mut span) = self.ident()?;
        if name != "has" {
            return Ok((name, span));
        }
        self.expect_punct("(")?;
        self.expect_punct(":")?;
        self.expect_word("active")?;
        span.end_col = self.expect_punct(")")?.end_col;
        Ok(("has(:active)".into(), span))
    }

    /// `:state`, through its block, its rows added to `attrs`; `literal` in
    /// a `style`. `owner` names the style or element.
    pub(super) fn state_part(
        &mut self,
        owner: &str,
        literal: bool,
        attrs: &mut Vec<Attr>,
    ) -> R<()> {
        let sm = self.mark();
        let colon = self.next().span;
        let (name, at) = self.state_name()?;
        let span = Span {
            end_col: at.end_col,
            ..colon
        };
        let state = format!(":{name}");
        if !STATES.contains(&name.as_str()) {
            return Err(SyntaxError {
                id: "syntax-state",
                message: format!(
                    "`{state}` is not a state Contract has; a state part is one of {}",
                    STATES
                        .iter()
                        .map(|s| format!("`:{s}`"))
                        .collect::<Vec<_>>()
                        .join(", ")
                ),
                span,
            });
        }
        if self.at_part() {
            self.part_in_state(owner, literal, attrs, &state)?;
            self.finish(sm, crate::cst::SyntaxKind::StateBlock);
            return Ok(());
        }
        if matches!(self.peek_kind(), TokenKind::Punct(":"))
            && !matches!(self.peek2(), TokenKind::Newline | TokenKind::Eof)
        {
            return Err(SyntaxError {
                id: "syntax-state",
                message: format!(
                    "`{state}` stands alone: a state part names one state, never a combination"
                ),
                span,
            });
        }
        if attrs
            .iter()
            .any(|a| a.name.starts_with(&format!("{state} ")))
        {
            return Err(SyntaxError {
                id: "syntax-state",
                message: format!("a second `{state}` in {owner}: write its rows in one block"),
                span,
            });
        }
        let within = format!("{owner} {state}");
        let declared = self.block_or_brace(|p| {
            if p.at_punct("#") {
                return p.state_child(&state, owner);
            }
            // A child or another block in a state: rows only (`name=value`).
            if p.at_state()
                || p.at_part()
                || (matches!(p.peek_kind(), TokenKind::Ident(_)) && !p.at_continuation())
            {
                return p.err(
                    "syntax-state",
                    format!("a block in `{state}`: a state part holds rows, and `#name:` with the rows of a child, never another state or part"),
                );
            }
            if literal {
                return p.literal_line(&within);
            }
            let mut rows = Vec::new();
            p.attr_line(&mut Vec::new(), &mut rows, true, None)?;
            p.item_end()?;
            Ok(rows)
        })?;
        let declared = declared.concat();
        self.finish(sm, crate::cst::SyntaxKind::StateBlock);
        if declared.is_empty() {
            return Err(SyntaxError {
                id: "syntax-empty-block",
                message: format!(
                    "`{state}` needs its rows indented under it: `background-color = \"accent.fill-pressed\"`"
                ),
                span,
            });
        }
        for a in declared {
            let property = a.name.rsplit(' ').next().unwrap_or(&a.name);
            Self::check_property_owner(property, a.span, &within)?;
            let name = state_attr(&state, &a.name);
            if attrs.iter().any(|b| b.name == name) {
                return Err(SyntaxError {
                    id: "syntax-duplicate-attr",
                    message: format!("`{}` appears twice in `{state}` of {owner}", a.name),
                    span: a.span,
                });
            }
            attrs.push(Attr { name, ..a });
        }
        Ok(())
    }

    /// `#name:` in `state`'s block, and the rows that the child with this `id` takes while its
    /// parent is in the state, under the child's name (`#dot opacity`).
    fn state_child(&mut self, state: &str, owner: &str) -> R<Vec<Attr>> {
        let sm = self.mark();
        let hash = self.next().span;
        let (name, at) = self.ident()?;
        let child = format!("#{name}");
        let refuse = |message: String| {
            Err(SyntaxError {
                id: "syntax-state",
                message,
                span: Span {
                    end_col: at.end_col,
                    ..hash
                },
            })
        };
        // An element's owner is its tag. A declaration (`style Row`) and a media block have two words.
        if owner.contains(' ') {
            return refuse(format!("`{child}` in {owner}: a child is named only in an element's own `{state}` block, outside `@media`"));
        }
        if state == ":has(:active)" {
            return refuse(format!("`{state}` paints the container. Put `background-color` directly in its block, or give `{child}` its own `:active` block."));
        }
        if crate::state::folded(state.trim_start_matches(':')) {
            return refuse(format!("`{child}` in `{state}`: the app knows this state, so choose the value on the child, as `opacity=(on ? 1 : 0.5)`. A name goes in `:active`, `:hover` or `:focus-visible`"));
        }
        let rows = self.block_or_brace(|p| {
            if !p.at_continuation() {
                return p.err(
                    "syntax-state",
                    format!("a block in `{child}`: a named child takes rows only, never a state, a part or another name"),
                );
            }
            let mut rows = Vec::new();
            p.attr_line(&mut Vec::new(), &mut rows, true, None)?;
            p.item_end()?;
            Ok(rows)
        })?;
        self.finish(sm, crate::cst::SyntaxKind::StateBlock);
        let rows = rows.into_iter().flatten().map(|a| Attr {
            name: format!("{child} {}", a.name),
            ..a
        });
        let rows: Vec<Attr> = rows.collect();
        if rows.is_empty() {
            return refuse(format!(
                "`{child}` needs its rows indented under it: `opacity=0.8`"
            ));
        }
        Ok(rows)
    }
}

/// Refuse a child that a state part names and the element does not have.
pub(super) fn check_children(attrs: &[Attr], children: &[Node]) -> R<()> {
    let mut named = attrs
        .iter()
        .filter_map(|a| Some((child_of(&a.name)?, a.span)))
        .peekable();
    if named.peek().is_none() {
        return Ok(());
    }
    let (mut ids, mut repeated) = (Vec::new(), Vec::new());
    ids_in(children, &mut ids, &mut repeated);
    let there = |name: &&str| ids.contains(name) && !repeated.contains(name);
    let Some((name, span)) = named.find(|(name, _)| !there(name)) else {
        return Ok(());
    };
    let message = if repeated.contains(&name) && ids.contains(&name) {
        format!("`#{name}` is also the name of an element inside a `for`: give one of the two another name")
    } else if repeated.contains(&name) {
        format!("`#{name}` is inside a `for`, which makes many of it: give each row its own state block, on the element that the `for` repeats")
    } else if ids.is_empty() {
        format!("no child is named `{name}`, and none has a name: give the child one, as `view#{name}`, in this component")
    } else {
        ids.dedup();
        let ids: Vec<String> = ids.iter().map(|id| format!("`#{id}`")).collect();
        format!(
            "no child is named `{name}`; the names in reach are {}",
            ids.join(", ")
        )
    };
    Err(SyntaxError {
        id: "syntax-state",
        message,
        span,
    })
}

/// The `id`s written as literals under an element, and those that a `for` under it repeats.
fn ids_in<'a>(nodes: &'a [Node], ids: &mut Vec<&'a str>, repeated: &mut Vec<&'a str>) {
    for node in nodes {
        if let Node::Element { attrs, .. } = node {
            ids.extend(attrs.iter().filter_map(|a| match &a.value {
                Expr::Str(id, _) if a.name == "id" => Some(id.as_str()),
                _ => None,
            }));
        }
        for list in node.child_lists() {
            if matches!(node, Node::Each { .. }) {
                let mut inner = Vec::new();
                ids_in(list, &mut inner, repeated);
                repeated.append(&mut inner);
            } else {
                ids_in(list, ids, repeated);
            }
        }
    }
}

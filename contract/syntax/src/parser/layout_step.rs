//! Geometry comparisons in viewport points, using the agent's `layout` reply.

use super::*;
use crate::{DuringOp, LayoutBox, LayoutOperand};
use std::collections::BTreeMap;

impl Parser<'_> {
    fn layout_dimension(&mut self) -> R<String> {
        if let TokenKind::Ident(word) = self.peek_kind() {
            if crate::LAYOUT_MEASURES.contains(&word.as_str()) {
                let word = word.clone();
                self.next();
                return Ok(word);
            }
        }
        self.err(
            "syntax-expected-step",
            format!(
                "`expect layout` needs a size (width, height), edge (left, right, top, bottom), position (x, y), center (centerX, centerY) or text baseline, found {}",
                describe(self.peek_kind())
            ),
        )
    }

    fn offset_err<T>(&self, detail: String) -> R<T> {
        let rhs = r#"`layout "<id>" <measure> + <points>` or `layout "<id>" <measure> - <points>`"#;
        let message = format!("`expect layout` {detail}; write {rhs}");
        self.err("syntax-expected-step", message)
    }

    fn layout_offset(&mut self) -> R<Option<f64>> {
        let TokenKind::Punct(op @ ("+" | "-")) = *self.peek_kind() else {
            return Ok(None);
        };
        self.next();
        let TokenKind::Number(points) = *self.peek_kind() else {
            return self.offset_err(format!(
                "offset after `{op}` needs a non-negative number, found {}",
                describe(self.peek_kind())
            ));
        };
        debug_assert!(points.is_finite() && points >= 0.0);
        self.next();
        let found = self.peek_kind();
        if matches!(found, TokenKind::Ident(unit) if unit != "within")
            || *found == TokenKind::Punct("%")
        {
            return self.offset_err(format!(
                "offset distance is in points, written bare; unexpected {}",
                describe(found)
            ));
        }
        Ok(Some(if op == "-" { 0.0 - points } else { points }))
    }

    /// A testId in quotes, or the bare name of a remembered box.
    fn layout_box(&mut self) -> R<LayoutBox> {
        if let TokenKind::Ident(_) = self.peek_kind() {
            return Ok(LayoutBox::Remembered(self.ident()?.0));
        }
        Ok(LayoutBox::Live(self.str_lit("a testId")?))
    }

    /// After `remember layout`, read the node and the name.
    pub(super) fn remember_layout(&mut self, span: Span) -> R<Step> {
        let target = self.str_lit("a testId")?;
        self.expect_word("as")?;
        let name = self.ident()?.0;
        Ok(Step::RememberLayout { target, name, span })
    }

    /// After `expect layout`, read the box, comparison and optional tolerance.
    pub(super) fn expect_layout(&mut self, span: Span) -> R<Step> {
        let target = self.layout_box()?;
        let dimension = self.layout_dimension()?;
        let comparison = if self.eat_punct("==") {
            StateComparison::Equal
        } else if self.eat_punct("<=") {
            StateComparison::AtMost
        } else if self.eat_punct(">=") {
            StateComparison::AtLeast
        } else {
            return self.offset_err(format!(
                "takes `==`, `<=` or `>=`, found {}",
                describe(self.peek_kind())
            ));
        };
        let value = if self.at_ident("layout") {
            self.next();
            LayoutOperand::BoxMeasure {
                target: self.layout_box()?,
                dimension: self.layout_dimension()?,
                offset: self.layout_offset()?,
            }
        } else {
            let n = self.step_number("a coordinate or size in viewport points")?;
            if n < 0. && matches!(dimension.as_str(), "width" | "height") {
                return self.err(
                    "syntax-expected-step",
                    "`expect layout` compares a size of 0 or more",
                );
            }
            LayoutOperand::Points(n)
        };
        let tolerance = if self.at_ident("within") {
            self.next();
            let n = self.step_number("a nonnegative tolerance in points")?;
            if n < 0. {
                return self.err(
                    "syntax-expected-step",
                    "layout tolerance must be nonnegative",
                );
            }
            Some(n)
        } else {
            None
        };
        if let TokenKind::Punct(op @ ("+" | "-")) = *self.peek_kind() {
            let reason = match &value {
                LayoutOperand::Points(_) => "does not take an offset after a bare number",
                LayoutOperand::BoxMeasure {
                    offset: Some(_), ..
                } => "takes at most one offset on a box measure before `within`",
                _ => "accepts an offset before `within` on a right-hand box measure",
            };
            return self.offset_err(format!("{reason}, found `{op}`"));
        }
        if let TokenKind::Ident(unit) = self.peek_kind() {
            return self.err(
                "syntax-expected-step",
                format!("`expect layout` compares in points, written bare; unexpected `{unit}`"),
            );
        }
        Ok(Step::ExpectLayout {
            target,
            dimension,
            comparison,
            value,
            tolerance,
            span,
        })
    }

    /// `await keyboard overlap` or `await keyboard no overlap`.
    pub(super) fn await_step(&mut self, span: Span) -> R<Step> {
        if !self.at_ident("keyboard") {
            return self.err(
                "syntax-expected-step",
                "`await` takes `keyboard overlap` or `keyboard no overlap`",
            );
        }
        self.next();
        let overlap = if self.at_ident("overlap") {
            self.next();
            true
        } else if self.at_ident("no") {
            self.next();
            if !self.at_ident("overlap") {
                return self.err(
                    "syntax-expected-step",
                    "`await keyboard no` takes `overlap`: write `await keyboard no overlap`",
                );
            }
            self.next();
            false
        } else {
            return self.err(
                "syntax-expected-step",
                "`await keyboard` takes `overlap` or `no overlap`",
            );
        };
        Ok(Step::AwaitKeyboard { overlap, span })
    }
}

/// Each remembered box has one name, and a check names only a box remembered before it.
pub(super) fn check(steps: &[Step]) -> R<()> {
    fn walk<'a>(steps: &'a [Step], saved: &mut BTreeMap<&'a str, Span>) -> R<()> {
        for step in steps {
            match step {
                Step::RememberLayout { name, span, .. } => {
                    if let Some(first) = saved.insert(name, *span) {
                        return duplicate("layout", name, *span, first);
                    }
                }
                Step::ExpectLayout {
                    target,
                    value,
                    span,
                    ..
                } => {
                    known(target, saved, *span)?;
                    if let LayoutOperand::BoxMeasure { target, .. } = value {
                        known(target, saved, *span)?;
                    }
                }
                Step::Perf { steps, .. } => walk(steps, saved)?,
                Step::Drag { during, path, .. } => {
                    let legs = path.iter().flat_map(|leg| &leg.during);
                    for op in during.iter().chain(legs) {
                        if let DuringOp::Expect(step) = op {
                            walk(std::slice::from_ref(step), saved)?;
                        }
                    }
                }
                _ => {}
            }
        }
        Ok(())
    }
    walk(steps, &mut BTreeMap::new())
}

fn known(target: &LayoutBox, saved: &BTreeMap<&str, Span>, span: Span) -> R<()> {
    let LayoutBox::Remembered(name) = target else {
        return Ok(());
    };
    if saved.contains_key(name.as_str()) {
        return Ok(());
    }
    let names: Vec<_> = saved.keys().map(|name| format!("`{name}`")).collect();
    let names = match names.is_empty() {
        true => "none".into(),
        false => names.join(", "),
    };
    Err(SyntaxError {
        id: "syntax-expected-step",
        message: format!(
            "no layout is remembered as `{name}` before this line; remembered: {names}. Use `remember layout \"<id>\" as {name}` earlier in this test, or quote a testId"
        ),
        span,
    })
}

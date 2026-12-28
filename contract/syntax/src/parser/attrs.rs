//! An element's attribute lines and a call's arguments.

use super::*;

fn range_usage(span: Span) -> R<Vec<Expr>> {
    Err(SyntaxError {
        id: "syntax-commit-text-range",
        message: "Write `commitTextRange(range=saved, replacement=some(text))`, or `replacement=none` to only check the range. To include surrounding text, give both `start=` and `end=`."
            .into(),
        span,
    })
}

impl Parser<'_> {
    /// Whether the line begins `name=`: an element's continued attributes.
    pub(super) fn at_continuation(&self) -> bool {
        matches!(
            (self.peek_kind(), self.peek2()),
            (TokenKind::Ident(_), TokenKind::Punct("="))
        ) || self.platform_attr_ahead()
    }

    /// One line of an element: `attr=expr` pairs and, on the element's own
    /// line, positional expressions.
    pub(super) fn attr_line(
        &mut self,
        positional: &mut Vec<Expr>,
        attrs: &mut Vec<Attr>,
        continuation: bool,
        element: Option<(&str, Span)>,
    ) -> R<()> {
        while !matches!(
            self.peek_kind(),
            TokenKind::Newline | TokenKind::Eof | TokenKind::Punct("{" | ":")
        ) {
            let platform = self.platform_attr_ahead();
            if platform
                || matches!(
                    (self.peek_kind(), self.peek2()),
                    (TokenKind::Ident(_), TokenKind::Punct("="))
                )
            {
                let mark = self.mark();
                let (raw_name, aspan) = if platform {
                    self.platform_attr_name()
                } else {
                    let TokenKind::Ident(name) = self.peek_kind() else {
                        unreachable!()
                    };
                    if name == "--" {
                        return self.err(
                            "syntax-expected-attr",
                            "A custom property needs a name after `--`. Write `--progress=1`, for example.",
                        );
                    }
                    let name = name.clone();
                    let aspan = self.bump();
                    self.bump();
                    (name, aspan)
                };
                let start = self.pos;
                let value_start = self.peek().span;
                let value = self.attr_value().map_err(|error| {
                    self.view_write_error(error, element, start, attrs.is_empty())
                })?;
                let value = self.apply_physical_unit(value)?;
                if matches!(raw_name.as_str(), "margin" | "margin-top" | "margin-bottom") {
                    self.margin_ranges
                        .push((aspan, value_start, self.tokens[self.pos - 1].span));
                }
                self.unquoted_unit(&raw_name, &value)?;
                let name = if raw_name == "style"
                    && !matches!(value, Expr::Str(..) | Expr::Template(..))
                {
                    crate::ast::STYLE_LIST_ATTR.to_string()
                } else {
                    raw_name
                };
                self.finish(mark, crate::cst::SyntaxKind::Attr);
                self.record_extent(aspan);
                if attrs.iter().any(|a: &Attr| a.name == name) {
                    return Err(SyntaxError {
                        id: "syntax-duplicate-attr",
                        message: format!("attribute `{name}` appears twice on the same element"),
                        span: aspan,
                    });
                }
                attrs.push(Attr {
                    name,
                    value,
                    span: aspan,
                    written: true,
                });
            } else if let Some(name) = self.boolean_attr(element.map_or("", |(tag, _)| tag)) {
                let aspan = self.bump();
                if attrs.iter().any(|a| a.name == name) {
                    return self.err(
                        "syntax-duplicate-attr",
                        format!("attribute `{name}` appears twice"),
                    );
                }
                attrs.push(Attr {
                    name: name.into(),
                    value: Expr::Bool(true, aspan),
                    span: aspan,
                    written: true,
                });
            } else if continuation {
                return self.err(
                    "syntax-expected-attr",
                    format!(
                        "a continued attribute line holds `name=value` pairs only, found {}",
                        describe(self.peek_kind())
                    ),
                );
            } else {
                let start = self.pos;
                let value = self.expr().map_err(|error| {
                    self.view_write_error(error, element, start, positional.is_empty())
                })?;
                positional.push(value);
            }
        }
        Ok(())
    }

    /// An attribute's value. A negation of a lone number, as the whole value,
    /// is the negative literal (`min=-40`, `margin-top=-8`, `step=-0.5`,
    /// `min=-1e300`; the formatter's `- 1` is the same), the number it is, as
    /// the positive one is: every place that reads a literal number reads it,
    /// it is a constant in the plan, and `margin-top=-8px` is the unquoted
    /// length it is. Anything else is the expression it was: `a - b`, `-x`,
    /// `-(1 + 2)`, `-8 + a`. A `-exact-` name is no `-`: the lexer makes one
    /// token of it where it is an attribute's name, and a string holds it
    /// anywhere else.
    pub(super) fn attr_value(&mut self) -> R<Expr> {
        let start = self.pos;
        Ok(match self.expr()? {
            Expr::Unary(UnOp::Neg, inner, minus) => match *inner {
                Expr::Number(n, at) => {
                    let span = Span {
                        end_col: if at.line == minus.line {
                            at.end_col
                        } else {
                            minus.end_col
                        },
                        ..minus
                    };
                    let mut expr = Expr::Number(-n, span);
                    self.record_expression(start, &mut expr);
                    expr
                }
                inner => Expr::Unary(UnOp::Neg, Box::new(inner), minus),
            },
            other => other,
        })
    }

    /// `width=10px` lexes as the number `10` and then a name `px` written
    /// against it: say it is a string rather than let `px` be an unknown name.
    pub(super) fn unquoted_unit(&self, attr: &str, value: &Expr) -> R<()> {
        let (Expr::Number(n, at), TokenKind::Ident(unit)) = (value, self.peek_kind()) else {
            return Ok(());
        };
        let next = self.peek().span;
        if next.line != at.line || next.col != at.end_col {
            return Ok(());
        }
        Err(SyntaxError {
            id: "syntax-unquoted-length",
            message: format!(
                "`{attr}={n}{unit}` needs quotes: a value with a unit is a string, `{attr}=\"{n}{unit}\"` (a bare number is pixels)"
            ),
            span: Span { end_col: next.end_col, ..*at },
        })
    }

    /// Keep the two original arguments first, followed by both offsets or neither.
    pub(super) fn range_args(&self, args: Vec<Expr>, span: Span) -> R<Vec<Expr>> {
        let mut values = [None, None, None, None];
        for arg in args {
            let at = match &arg {
                Expr::NamedArg(name, ..) => ["range", "replacement", "start", "end"]
                    .iter()
                    .position(|n| n == name),
                _ => None,
            };
            match (at, arg) {
                (Some(at), Expr::NamedArg(_, value, _)) if values[at].is_none() => {
                    values[at] = Some(*value);
                }
                (_, arg) => return range_usage(arg.span()),
            }
        }
        match values {
            [Some(range), Some(replacement), None, None] => Ok(vec![range, replacement]),
            [Some(range), Some(replacement), Some(start), Some(end)] => {
                Ok(vec![range, replacement, start, end])
            }
            _ => range_usage(span),
        }
    }

    pub(super) fn call_args(&mut self) -> R<Vec<Expr>> {
        let (mut out, mut deepest) = (Vec::new(), 0);
        while !self.at_punct(")") {
            let start = self.pos;
            let mut arg = if let Some(words) = self.dotted_name_ahead() {
                self.dotted_arg(words)?
            } else if matches!(self.peek_kind(), TokenKind::Ident(_))
                && matches!(self.peek2(), TokenKind::Punct("=" | ":"))
            {
                let (name, span) = self.field_name()?;
                if self.at_punct(":") {
                    return self.err(
                        "syntax-named-argument",
                        format!("named arguments use `{name}=value`, not `{name}: value`"),
                    );
                }
                self.expect_punct("=")?;
                let value = self.expr()?;
                self.last += 1;
                Expr::NamedArg(name, Box::new(value), span)
            } else if self.arrow_ahead() {
                self.arrow()?
            } else {
                self.expr()?
            };
            if matches!(arg, Expr::NamedArg(..)) {
                self.record_expression(start, &mut arg);
            }
            deepest = deepest.max(self.last);
            out.push(arg);
            if !self.eat_punct(",") {
                break;
            }
        }
        self.expect_punct(")")?;
        self.last = deepest;
        Ok(out)
    }
}

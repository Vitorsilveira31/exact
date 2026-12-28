use super::*;

impl Emitter<'_> {
    /// An element's attributes: its values, and its handlers as (event,
    /// action, curried arguments).
    pub(super) fn attrs(
        &self,
        attrs: &[contract_syntax::Attr],
    ) -> Result<(Vec<String>, Vec<String>), CompileError> {
        let mut props = Vec::new();
        let mut handlers = Vec::new();
        for a in attrs {
            match contract_lower::tags::attr_valued(&a.name, &a.value) {
                Some(contract_lower::tags::AttrTarget::Handler(event)) => {
                    let (action, args): (&str, &[Expr]) = match &a.value {
                        Expr::Ident(action, _) => (action, &[]),
                        Expr::Call(action, args, _) => (action, args),
                        _ => return Err(refuse("a handler names an action", a.span)),
                    };
                    handlers.push(format!(
                        "({}, {}, {})",
                        string(event),
                        string(action),
                        list(args, |x| self.expr(x))?
                    ));
                }
                _ => props.push(format!("({}, {})", string(&a.name), self.expr(&a.value)?)),
            }
        }
        Ok((props, handlers))
    }

    pub(super) fn nodes(&self, nodes: &[Node]) -> Result<String, CompileError> {
        list(nodes, |n| self.node(n))
    }

    fn node(&self, n: &Node) -> Result<String, CompileError> {
        Ok(match n {
            Node::Element {
                tag,
                positional,
                attrs,
                children,
                ..
            } => {
                let (props, handlers) = self.attrs(attrs)?;
                format!(
                    "(.element {} {} [{}] [{}] {})",
                    string(tag),
                    list(positional, |x| self.expr(x))?,
                    props.join(", "),
                    handlers.join(", "),
                    self.nodes(children)?
                )
            }
            Node::When {
                tag,
                cond,
                then,
                otherwise,
                ..
            } => format!(
                "(.when {tag} {} {} {})",
                self.expr(cond)?,
                self.nodes(then)?,
                self.nodes(otherwise)?
            ),
            Node::Each {
                tag,
                var,
                index,
                list: items,
                key,
                body,
                ..
            } => format!(
                "(.each {tag} {} {} {} {} {})",
                string(var),
                match index {
                    Some(i) => format!("(.some {})", string(i)),
                    None => ".none".into(),
                },
                self.expr(items)?,
                self.expr(key)?,
                self.nodes(body)?
            ),
            Node::Match {
                tag,
                subject,
                some,
                none,
                ..
            } => format!(
                "(.matchN {tag} {} {} {} {})",
                self.expr(subject)?,
                string(&some.0),
                self.nodes(&some.1)?,
                self.nodes(none)?
            ),
            Node::Use { name, span, .. } => {
                return Err(refuse(format!("`{name}` was not expanded"), *span))
            }
            Node::Children { span } => return Err(refuse("`children` was not expanded", *span)),
            Node::MatchArms { span, .. }
            | Node::Let { span, .. }
            | Node::WithStyle { span, .. }
            | Node::Empty(span)
            | Node::Section { span, .. }
            | Node::Slot { span, .. }
            | Node::Hole(span) => return Err(refuse("vNext node is not emitted to Lean", *span)),
        })
    }
}

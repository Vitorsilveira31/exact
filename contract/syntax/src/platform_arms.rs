//! The program for one platform (LLP 1258.003 D4): the view without the arms and the alternatives
//! that a condition on `exactPage().platform` never takes there.
//!
//! A condition is judged at its place in the tree, by the names bound there. Its span does not
//! identify it: a fragment called twice puts one span under two scopes.

use crate::ast::{Attr, BinOp, Component, Expr, File, Node, UnOp, STYLE_LIST_ATTR};
use crate::walk::Binds;
use std::borrow::Cow;
use std::collections::BTreeMap;

/// The source that answers with the page's facts.
const PAGE: &str = "exactPage";

/// What an expression says on the target.
#[derive(Clone, Copy, PartialEq)]
enum Fact {
    /// The answer of [`PAGE`].
    Page,
    /// Its `platform`.
    Platform,
    /// Whether a condition on the platform holds.
    Is(bool),
}

/// The names in scope that hold a fact.
type Facts = BTreeMap<String, Fact>;

struct Platform<'a> {
    name: &'a str,
    known: &'a [&'a str],
}

/// A merged program before normalization, with only what `platform` shows. `None` if it compares
/// the device's platform with none of the `known` names, so nothing can be left out.
///
/// An `@section` guard stays: normalization turns it into an `if` later. So does a condition that
/// can change or that another source answers.
pub fn select_platform(file: &File, platform: &str, known: &[&str]) -> Option<File> {
    let target = Platform {
        name: platform,
        known,
    };
    // A module or an app source of that name answers instead of the device.
    let taken = file.modules.iter().any(|module| module.name == PAGE)
        || file.sources.iter().any(|source| source.name == PAGE);
    if taken || !known.contains(&platform) || !target.compared(file) {
        return None;
    }
    let mut selected = file.clone();
    // The whole program is normalized too, and reports a fragment that cannot expand.
    crate::normalize_vnext::expand_local_fragments(&mut selected).ok()?;
    let facts = target.facts(&selected);
    let mut changed = false;
    for (component, facts) in selected.components.iter_mut().zip(&facts) {
        if facts.is_empty() {
            continue;
        }
        let derives = component.derives.iter_mut();
        let provided = component.provides.iter_mut().chain(&mut component.exposes);
        for binding in derives.chain(provided) {
            changed |= target.choose(&mut binding.expr, facts, false);
        }
        changed |= target.select(&mut component.view, facts);
    }
    changed.then_some(selected)
}

/// The facts of `outer` under `bound` names.
fn visible<'a>(outer: &'a Facts, bound: Binds<'_>) -> Cow<'a, Facts> {
    let mut facts = Cow::Borrowed(outer);
    if bound.iter().any(|name| outer.contains_key(name)) {
        facts.to_mut().retain(|name, _| !bound.contains(name));
    }
    facts
}

impl Platform<'_> {
    /// Whether an app that reads the page compares anything with a platform's name.
    fn compared(&self, file: &File) -> bool {
        let mut resources = file.components.iter().flat_map(|c| &c.resources);
        if !resources.any(|resource| resource.source == PAGE) {
            return false;
        }
        let fragments = file.names.vnext().map(|vnext| &vnext.fragments);
        let views = (file.components.iter().map(|c| &c.view))
            .chain(fragments.into_iter().flatten().map(|(_, f)| &f.body));
        let shown = views
            .flat_map(|view| Node::walk(view))
            .flat_map(Node::exprs);
        let bindings = file.components.iter().flat_map(Component::bindings);
        let mut all = shown.chain(bindings.map(|b| &b.expr)).flat_map(Expr::walk);
        all.any(|expr| {
            let Expr::Binary(BinOp::Eq | BinOp::Ne, left, right, _) = expr else {
                return false;
            };
            [left, right]
                .iter()
                .any(|side| matches!(&***side, Expr::Str(name, _) if self.names(name)))
        })
    }

    fn names(&self, name: &str) -> bool {
        self.known.contains(&name)
    }

    /// What each component of `file` knows. A component injects a fact if every component that
    /// provides the name provides that fact: then its place in the tree does not matter.
    fn facts(&self, file: &File) -> Vec<Facts> {
        let mut injected = Facts::new();
        loop {
            let facts: Vec<_> = (file.components.iter())
                .map(|component| self.known_to(component, file, &injected))
                .collect();
            let mut provided = BTreeMap::<&str, Option<Fact>>::new();
            for (component, facts) in file.components.iter().zip(&facts) {
                for binding in component.provider_bindings() {
                    let fact = self.fact(&binding.expr, facts);
                    let all = provided.entry(&binding.name).or_insert(fact);
                    *all = all.filter(|all| Some(*all) == fact);
                }
            }
            let next = provided.into_iter();
            let next = next.filter_map(|(name, fact)| Some((name.to_owned(), fact?)));
            let next: Facts = next.collect();
            if next == injected {
                return facts;
            }
            injected = next;
        }
    }

    /// The names of `component` that always hold a fact. A gate or a placeholder can replace the
    /// device's answer, and a default the provided one where no component provides it.
    ///
    /// A component that declares a name twice knows nothing, and the type check refuses it. So a name
    /// never changes its fact, and the loops here and in [`Self::facts`] only add some.
    fn known_to(&self, component: &Component, file: &File, injected: &Facts) -> Facts {
        let injects = component.injects.iter().map(|param| &param.name);
        let resources = component.resources.iter().map(|r| &r.name);
        let mut names: Vec<_> = injects.chain(resources).collect();
        names.extend(component.derives.iter().map(|derive| &derive.name));
        names.sort_unstable();
        if names.windows(2).any(|pair| pair[0] == pair[1]) {
            return Facts::new();
        }
        let root = file.names.vnext().and_then(|vnext| vnext.app.as_ref());
        let root = root.map_or(&file.components[0].name, |app| &app.root);
        let provides = |c: &Component, name: &str| {
            c.name == *root && c.provides.iter().any(|b| b.name == name)
        };
        let settled = |name: &str| {
            file.prop_default(&component.name, name).is_none()
                || file.components.iter().any(|c| provides(c, name))
        };
        let names = component.injects.iter().map(|param| &param.name);
        let mut facts: Facts = names
            .filter(|name| settled(name))
            .filter_map(|name| Some((name.clone(), *injected.get(name)?)))
            .collect();
        let pages = component.resources.iter();
        let pages = pages.filter(|r| r.source == PAGE && crate::inline::reads_device(r));
        facts.extend(pages.map(|r| (r.name.clone(), Fact::Page)));
        // A derive can read one that is written below it.
        loop {
            let known = facts.len();
            for derive in &component.derives {
                if let Some(fact) = self.fact(&derive.expr, &facts) {
                    facts.insert(derive.name.clone(), fact);
                }
            }
            if facts.len() == known {
                return facts;
            }
        }
    }

    /// The fact that `expr` holds: a name, `page.platform`, a comparison of it by `==` or `!=` with
    /// the operands in either order, or decided conditions under `!`, `&&` and `||`.
    ///
    /// The right operand of `&&` and `||` counts only where it runs. An undecided left operand always
    /// runs and can trap, so it leaves the condition undecided.
    fn fact(&self, expr: &Expr, facts: &Facts) -> Option<Fact> {
        match expr {
            Expr::Ident(name, _) => facts.get(name).copied(),
            Expr::Member(page, field, _) if field == "platform" => {
                (self.fact(page, facts)? == Fact::Page).then_some(Fact::Platform)
            }
            Expr::Unary(UnOp::Not, of, _) => match self.fact(of, facts)? {
                Fact::Is(holds) => Some(Fact::Is(!holds)),
                Fact::Page | Fact::Platform => None,
            },
            Expr::Binary(op @ (BinOp::And | BinOp::Or), left, right, _) => {
                match self.fact(left, facts)? {
                    Fact::Is(holds) if holds == (*op == BinOp::Or) => Some(Fact::Is(holds)),
                    Fact::Is(_) => self.fact(right, facts),
                    Fact::Page | Fact::Platform => None,
                }
            }
            Expr::Binary(op @ (BinOp::Eq | BinOp::Ne), left, right, _) => {
                let ((Expr::Str(name, _), read) | (read, Expr::Str(name, _))) = (&**left, &**right)
                else {
                    return None;
                };
                let decided = self.names(name) && self.fact(read, facts)? == Fact::Platform;
                decided.then_some(Fact::Is((name == self.name) == (*op == BinOp::Eq)))
            }
            _ => None,
        }
    }

    /// Replace each decided `if` by its arm, and each decided `?:` of an attribute, an argument or
    /// a text by its value. Whether there was one.
    fn select(&self, nodes: &mut Vec<Node>, facts: &Facts) -> bool {
        let mut changed = false;
        let mut at = 0;
        while at < nodes.len() {
            if let Node::When {
                cond,
                then,
                otherwise,
                ..
            } = &mut nodes[at]
            {
                if let Some(Fact::Is(holds)) = self.fact(cond, facts) {
                    let arm = std::mem::take(if holds { then } else { otherwise });
                    nodes.splice(at..=at, arm);
                    changed = true;
                    continue;
                }
            }
            let element = matches!(&nodes[at], Node::Element { .. });
            let (texts, attrs): (&mut [Expr], &mut [Attr]) = match &mut nodes[at] {
                Node::Element {
                    positional, attrs, ..
                } => (positional, attrs),
                Node::Use { args: attrs, .. }
                | Node::WithStyle { attrs, .. }
                | Node::Section { attrs, .. } => (&mut [], attrs),
                _ => (&mut [], &mut []),
            };
            for text in texts {
                changed |= self.choose(text, facts, false);
            }
            for attr in attrs {
                let styles = match &mut attr.value {
                    Expr::List(items, _) if attr.name == STYLE_LIST_ATTR => items,
                    value => std::slice::from_mut(value),
                };
                let styled = element && (attr.name == "class" || attr.name == STYLE_LIST_ATTR);
                for value in styles {
                    changed |= self.choose(value, facts, styled);
                }
            }
            for (list, bound) in nodes[at].scoped_child_lists_mut() {
                changed |= self.select(list, &visible(facts, bound));
            }
            at += 1;
        }
        changed
    }

    /// Replace each decided `?:` in `expr` by its value. Whether there was one. A value with `none`
    /// or `[]` keeps both alternatives, because the other one settles its type. For a style, `none`
    /// is a name.
    fn choose(&self, expr: &mut Expr, facts: &Facts, style: bool) -> bool {
        let mut changed = false;
        while let Expr::Ternary(cond, yes, no, span) = expr {
            let Some(Fact::Is(holds)) = self.fact(cond, facts) else {
                break;
            };
            let value = if holds { yes } else { no };
            let untyped = |e: &Expr| match e {
                Expr::None(_) => true,
                Expr::List(items, _) => items.is_empty(),
                _ => false,
            };
            if !style && value.walk().any(untyped) {
                break;
            }
            *expr = std::mem::replace(&mut **value, Expr::None(*span));
            changed = true;
        }
        for (operand, bound) in expr.scoped_operands_mut() {
            changed |= self.choose(operand, &visible(facts, bound), false);
        }
        changed
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const KNOWN: [&str; 3] = ["ios", "android", "web"];
    const DEVICE: &str = "  resource page = exactPage() as shape Page\n";

    fn parse(body: &str) -> File {
        let source = format!("type Page = {{ platform: string }}\n\ncomponent App:\n{body}");
        crate::parse(&source).expect("parses")
    }

    /// The texts and the undecided `if`s of the app for `platform`.
    fn shown(file: &File, platform: &str) -> Option<String> {
        let selected = select_platform(file, platform, &KNOWN)?;
        let view = &selected.components[0].view;
        let words = Node::walk(view).filter_map(|node| match node {
            Node::Element { positional, .. } => match positional.first() {
                Some(Expr::Str(text, _)) => Some(text.clone()),
                _ => None,
            },
            Node::When { .. } => Some("if".into()),
            _ => None,
        });
        Some(words.collect::<Vec<_>>().join(" "))
    }

    #[test]
    fn an_if_on_the_platform_becomes_its_arm() {
        let file = parse(&format!(
            "{DEVICE}  view:
    column:
      if page.platform == \"web\":
        text \"web\"
      elif \"ios\" != page.platform:
        text \"other\"
      else:
        text \"ios\"
      text \"end\"
"
        ));
        for (platform, texts) in [
            ("web", "web end"),
            ("android", "other end"),
            ("ios", "ios end"),
        ] {
            assert_eq!(shown(&file, platform).as_deref(), Some(texts));
        }
        assert_eq!(shown(&file, "watch"), None);
    }

    #[test]
    fn each_call_of_a_fragment_reads_the_page_of_its_own_place() {
        // The row's `page` is app data, under the span that the outer calls have too.
        let file = parse(&format!(
            "{DEVICE}  state rows: Page[] = [Page(platform=\"ios\")]
  fragment label():
    if page.platform == \"web\":
      text \"web\"
    else:
      text \"other\"
  view:
    column:
      label()
      for page in rows key=page.platform:
        label()
      label()
"
        ));
        assert_eq!(shown(&file, "web").as_deref(), Some("web if web other web"));
        assert_eq!(
            shown(&file, "ios").as_deref(),
            Some("other if web other other")
        );
    }

    #[test]
    fn a_condition_that_the_device_does_not_settle_keeps_both_arms() {
        for (declared, condition) in [
            ("  state page = Page(platform=\"ios\")\n", "page.platform == \"web\""),
            (
                "  state on = true\n  resource page = exactPage() when on as shape Page else empty()\n",
                "page.platform == \"web\"",
            ),
            ("  resource page = facts() as shape Page\n", "page.platform == \"web\""),
            (DEVICE, "page.platform == \"wbe\""),
            // The first operand runs, and it could trap.
            (DEVICE, "ready || page.platform == \"web\""),
            (DEVICE, "ready && page.platform == \"ios\""),
            (DEVICE, "page.platform == \"web\" && ready"),
            (DEVICE, "page.platform == \"ios\" || ready"),
            (DEVICE, "page.shell == \"web\""),
        ] {
            let file = parse(&format!(
                "{declared}  view:\n    column:\n      if {condition}:\n        text \"a\"\n"
            ));
            assert_eq!(shown(&file, "web"), None, "{declared}{condition}");
        }
    }

    #[test]
    fn a_compound_condition_is_decided_by_the_operands_that_run() {
        for (condition, web, ios) in [
            ("ios || page.platform == \"android\"", "no", "yes"),
            ("!(ios || page.platform == \"android\")", "yes", "no"),
            (
                "page.platform != \"ios\" && \"android\" != page.platform",
                "yes",
                "no",
            ),
            // The second operand runs on one of the two.
            ("ios && ready", "no", "if yes no"),
            ("!ios || ready", "yes", "if yes no"),
            ("ios && (ready || ios)", "no", "if yes no"),
        ] {
            let file = parse(&format!(
                "{DEVICE}  state ready = true
  derive ios = page.platform == \"ios\"
  view:
    column:
      if {condition}:
        text \"yes\"
      else:
        text \"no\"
      if page.platform == \"web\":
        text \"end\"
"
            ));
            let web = format!("{web} end");
            assert_eq!(shown(&file, "web"), Some(web), "{condition}");
            assert_eq!(shown(&file, "ios").as_deref(), Some(ios), "{condition}");
        }
    }

    #[test]
    fn a_value_that_compares_the_platform_becomes_its_alternative() {
        let file = parse(&format!(
            "{DEVICE}  state rows: Page[] = [Page(platform=\"ios\")]
  derive word = web ? \"web\" : \"other\"
  derive web = page.platform == \"web\"
  derive tip = word == \"\" ? none : web ? none : some(\"tip\")
  view:
    column gap=(web ? 4 : 8):
      text (page.platform == \"ios\" ? \"ios\" : \"not ios\")
      if !web:
        text \"native\"
      for page in rows key=page.platform:
        text (page.platform == \"web\" ? \"a\" : \"b\")
"
        ));
        assert_eq!(shown(&file, "web").as_deref(), Some("not ios"));
        assert_eq!(shown(&file, "ios").as_deref(), Some("ios native"));
        let web = select_platform(&file, "web", &KNOWN).unwrap();
        let app = &web.components[0];
        assert!(matches!(&app.derives[0].expr, Expr::Str(word, _) if word == "web"));
        let undecided = |file: &File| {
            let tip = file.components[0].derives[2].expr.walk();
            tip.filter(|e| matches!(e, Expr::Ternary(..))).count()
        };
        // Only the other alternative of `none` gives it a type.
        assert_eq!(undecided(&web), 2);
        let ios = select_platform(&file, "ios", &KNOWN).unwrap();
        assert_eq!(undecided(&ios), 1);
        let gap = app.view[0].exprs().next();
        assert!(matches!(gap, Some(Expr::Number(4.0, _))));
        // The row's `page` is app data.
        let row = Node::walk(&app.view).last().unwrap();
        assert!(matches!(row.exprs().next(), Some(Expr::Ternary(..))));
    }

    #[test]
    fn an_empty_value_is_taken_only_for_a_style() {
        for (view, undecided) in [
            ("column class=(web ? Big : none):\n      text \"a\"", 0),
            (
                "column class=((web ? [1] : []).length > 0 ? Big : none):\n      text \"a\"",
                2,
            ),
            ("column gap=(web ? 4 : none):\n      text \"a\"", 1),
            ("Chip(class=(web ? \"a\" : none))", 1),
        ] {
            let file = parse(&format!(
                "{DEVICE}  derive web = page.platform == \"web\"
  derive name = web ? \"web\" : \"other\"
  view:
    {view}

component Chip:
  props:
    class: option<string>
  view:
    text (class ?? \"b\")

style Big:
  font-size=20
"
            ));
            let ios = select_platform(&file, "ios", &KNOWN).unwrap();
            let values = ios.components[0].view[0].exprs().flat_map(Expr::walk);
            let open = values.filter(|e| matches!(e, Expr::Ternary(..)));
            assert_eq!(open.count(), undecided, "{view}");
        }
    }

    #[test]
    fn a_component_injects_what_every_provider_of_the_name_provides() {
        let words = |provided: &str, inject: &str, more: &str| {
            let file = parse(&format!(
                "{DEVICE}  provide:
    {provided}
  view:
    Outer()

component Outer:
  inject:
    {inject}
{more}  view:
    if {}:
      text \"web\"
    else:
      text \"other\"
",
                if inject.contains("bool") {
                    "web"
                } else if inject.contains("string") {
                    "platform == \"web\""
                } else {
                    "page.platform == \"web\""
                }
            ));
            let selected = select_platform(&file, "web", &KNOWN)?;
            let nodes = Node::walk(&selected.components[1].view);
            let texts = nodes.filter_map(|node| match node.exprs().next() {
                Some(Expr::Str(text, _)) => Some(text.clone()),
                _ => None,
            });
            Some(texts.collect::<Vec<_>>().join(" "))
        };
        let web = Some("web".to_owned());
        assert_eq!(words("page", "page: Page", ""), web);
        assert_eq!(
            words("platform = page.platform", "platform: string", ""),
            web
        );
        assert_eq!(
            words("web = page.platform == \"web\"", "web: bool", ""),
            web
        );
        // The root provides the name, so the default is for a preview only.
        assert_eq!(
            words("page", "page: Page = Page(platform=\"ios\")", ""),
            web
        );
        // Another provider can be the nearest one.
        let other = "  provide:\n    page = Page(platform=\"ios\")\n";
        assert_eq!(words("page", "page: Page", other), None);
        assert_eq!(
            words("page = Page(platform=\"ios\")", "page: Page", ""),
            None
        );
    }

    #[test]
    fn a_name_that_is_declared_twice_holds_nothing() {
        let file = parse(&format!(
            "{DEVICE}  inject:
    x: bool
    t: bool
  derive t = !x
  derive x = page.platform == \"web\"
  derive x = t
  provide:
    x = x
    t = t
  view:
    column:
      if x:
        text \"a\"
"
        ));
        assert_eq!(shown(&file, "web"), None);
    }

    #[test]
    fn a_module_that_answers_as_exact_page_is_not_the_device() {
        let mut file = parse(&format!(
            "{DEVICE}  view:\n    column:\n      if page.platform == \"web\":\n        text \"a\"\n"
        ));
        assert_eq!(shown(&file, "web").as_deref(), Some("a"));
        let source = "source exactPage() -> Page:\n  get \"/page\"\n";
        file.sources = crate::parse(source).expect("parses").sources;
        assert_eq!(file.sources.len(), 1);
        assert_eq!(shown(&file, "web"), None);
    }
}

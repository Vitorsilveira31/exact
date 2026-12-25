//! `requires="navigation-bar"` keeps a `header` the one that iOS shows as its route's
//! navigation bar, by the rule of `exact_schema::bars::inspect_header`. A button that takes
//! its title from the system needs the same, for on the page it is empty. The compiler checks
//! it in the expanded view, whichever component holds the header, and the plan carries nothing.
//! What a condition decides while the app runs is refused, except the choice of the header.

use super::{after_metadata, computed, has, header_bar, literal, nested_header, routeless_header};
use crate::{grouped::REQUIRES, menus::BUTTON_ROLE, routes::NavPlace, LowerError};
use contract_syntax::inline::routes::{declared_router, ROUTE_ENTRY_VAR};
use contract_syntax::{Attr, File, Node, Span, StyleDecl};
use std::collections::BTreeSet;

type Route<'a> = (&'a [Attr], &'a [Node]);

pub(super) fn refusals(view: &[Node], file: &File) -> Vec<LowerError> {
    if !any(view, &|node| asks(node, &file.styles).is_some()) {
        return Vec::new();
    }
    let mut check = Check {
        styles: &file.styles,
        routed: declared_router(file).is_some(),
        out: Vec::new(),
    };
    check.walk(
        view,
        &NavPlace::Outside,
        Spot::Root,
        Err("no route holds it"),
    );
    // A component used twice is inlined twice: one refusal for its source.
    let mut seen = BTreeSet::new();
    let mut out = check.out;
    out.retain(|refused| seen.insert((refused.span, refused.message.clone())));
    out
}

/// What needs a header to be the bar.
#[derive(Clone, Copy, PartialEq)]
enum Asks {
    Requires,
    Role,
}

fn asks(node: &Node, styles: &[StyleDecl]) -> Option<Asks> {
    match node {
        Node::Element {
            tag,
            attrs,
            children,
            ..
        } if tag == "header" => {
            if literal(attrs, REQUIRES) == Some("navigation-bar") {
                return Some(Asks::Requires);
            }
            has_role(children, styles).then_some(Asks::Role)
        }
        _ => None,
    }
}

fn has_role(nodes: &[Node], styles: &[StyleDecl]) -> bool {
    nodes.iter().any(|node| match node {
        Node::Element { attrs, .. } => {
            super::width::rows(attrs, styles)
                .is_some_and(|rows| rows.iter().any(|a| a.name == BUTTON_ROLE))
                || has(attrs, BUTTON_ROLE)
        }
        node => node.child_lists().any(|list| has_role(list, styles)),
    })
}

/// Whether `outlet` made the loop of this name. Expansion can number the name.
fn outlet(var: &str) -> bool {
    var.split('#').next() == Some(ROUTE_ENTRY_VAR)
}

fn any(nodes: &[Node], test: &dyn Fn(&Node) -> bool) -> bool {
    (nodes.iter()).any(|node| test(node) || node.child_lists().any(|list| any(list, test)))
}

/// Where a node stands among the screens that `outlet` puts in for declared `routes`. Their
/// `navigationKey` is not written yet, so `NavPlace` does not see them.
#[derive(Clone, Copy, PartialEq)]
enum Spot {
    /// The app's view.
    Root,
    /// A child of the view's element, or of a tab panel in it, where iOS looks for screens.
    Child,
    /// The branches and roots of the screens.
    Screen,
    Deeper,
}

struct Check<'a> {
    styles: &'a [StyleDecl],
    /// Whether the app declares `routes`. Without them a release build links no bar.
    routed: bool,
    out: Vec<LowerError>,
}

impl Check<'_> {
    /// `route` is the route around `nodes`, or why there is none.
    fn walk<'n>(
        &mut self,
        nodes: &'n [Node],
        place: &NavPlace,
        spot: Spot,
        route: Result<Route<'n>, &'static str>,
    ) {
        for (index, node) in nodes.iter().enumerate() {
            let first_root = spot == Spot::Root && index == 0;
            let Node::Element {
                tag,
                attrs,
                children,
                span,
                ..
            } = node
            else {
                let named = matches!(node, Node::Let { .. } | Node::WithStyle { .. });
                let (spot, route) = match (node, spot) {
                    (Node::Each { var, .. }, Spot::Child) if outlet(var) => (Spot::Screen, route),
                    (Node::Each { var, .. }, _) if outlet(var) => (
                        Spot::Deeper,
                        Err("a view around the `outlet` keeps iOS from finding its screens"),
                    ),
                    (_, Spot::Root) if !(first_root && named) => (Spot::Deeper, route),
                    _ => (spot, route),
                };
                for list in node.child_lists() {
                    self.walk(list, place, spot, route);
                }
                continue;
            };
            if let Some(asks) = asks(node, self.styles) {
                let route = match asks {
                    Asks::Role if !self.routed => Err("the app declares no `routes`"),
                    _ => route,
                };
                if let Err((span, why)) = bar(node, attrs, children, route, self.styles) {
                    self.out.push(LowerError {
                        id: "lower-route-bar",
                        message: match asks {
                            Asks::Requires => format!(
                                "This `header` requires `navigation-bar`, but {why}. Change that or remove `requires`."
                            ),
                            Asks::Role => format!(
                                "`{BUTTON_ROLE}` needs this `header` to be the navigation bar, but {why}. Change that, or give the button a title and remove the role."
                            ),
                        },
                        span,
                    });
                }
            }
            // A place that is refused names itself elsewhere.
            let Ok(next) = place.enter(first_root, tag, attrs, children, *span) else {
                continue;
            };
            let inside = if spot == Spot::Screen || place.is_route(attrs) {
                Ok((attrs.as_slice(), children.as_slice()))
            } else {
                route
            };
            let panel = spot == Spot::Child && literal(attrs, "role") == Some("tabpanel");
            let spot = if first_root || panel {
                Spot::Child
            } else {
                Spot::Deeper
            };
            self.walk(children, &next, spot, inside);
        }
    }
}

fn bar(
    header: &Node,
    attrs: &[Attr],
    children: &[Node],
    route: Result<Route<'_>, &'static str>,
    styles: &[StyleDecl],
) -> Result<(), (Span, String)> {
    let refuse = |why: &str| Err((header.span(), why.to_owned()));
    let (route, screen) = match route {
        Ok(route) => route,
        Err(why) => return refuse(why),
    };
    if literal(route, "navigationBar") == Some("none") {
        return refuse("its route has `navigationBar=\"none\"`");
    }
    if computed(route, "navigationBar") {
        return refuse("its route decides `navigationBar` while the app runs");
    }
    if !opens(screen, header) {
        let Some(first) = first(screen) else {
            return refuse("it is not its route's first child");
        };
        let what = match first {
            Node::Element { tag, .. } => format!("`{tag}`"),
            _ => "a condition or a loop".into(),
        };
        let at = |node: &Node| std::ptr::eq(node, header);
        let place = if any(std::slice::from_ref(first), &at) {
            "is around it"
        } else {
            "comes before it"
        };
        return Err((
            first.span(),
            format!("{what} {place}, and only a route's first child becomes the bar"),
        ));
    }
    let classed = super::width::rows(attrs, styles).is_some_and(|rows| {
        ["display", "appearance"]
            .iter()
            .any(|name| routeless_header::none_or_computed(&rows, name))
    });
    if classed || nested_header::no_bar(attrs) || has(attrs, "popover") {
        return refuse("it can be hidden, or it draws itself with `appearance`");
    }
    match routeless_header::headings(children, styles) {
        Some(1) => Ok(()),
        Some(0) if header_bar::untitled(header, styles) => Ok(()),
        Some(0) => refuse("it has no `text role=\"heading\"`, and not all of it is a bar item"),
        Some(count) => refuse(&format!("it has {count} headings, and a bar takes one")),
        None => refuse("a condition decides how many headings it has"),
    }
}

/// The first node that a screen draws, inside blocks such as `let` that only name something.
fn first(nodes: &[Node]) -> Option<&Node> {
    match after_metadata(nodes).first()? {
        Node::Let { body, .. } | Node::WithStyle { body, .. } | Node::Section { body, .. } => {
            first(body)
        }
        node => Some(node),
    }
}

/// Whether the route starts with `header`, or with a choice that can start with it.
fn opens(nodes: &[Node], header: &Node) -> bool {
    match first(nodes) {
        None => false,
        Some(node) if std::ptr::eq(node, header) => true,
        Some(Node::Element { .. } | Node::Each { .. }) => false,
        Some(choice) => choice.child_lists().any(|list| opens(list, header)),
    }
}

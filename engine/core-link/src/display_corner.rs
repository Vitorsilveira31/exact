//! The radius of a corner that reads the display's, as the few numbers its paint operation holds.
use exact_core_plan::paint::DisplayRadius;
use exact_kernel_style::style::calc::{Comparison, EnvTerm, Node, Unit};
use exact_kernel_style::style::env::DISPLAY_CORNER;

pub(super) fn named(text: &str) -> bool {
    text.to_ascii_lowercase().contains(DISPLAY_CORNER)
}

/// `max(by * display + plus, least)`. Without `display` it is a constant.
#[derive(Clone, Copy)]
struct Radius {
    by: f64,
    plus: f64,
    least: f64,
    /// The operand's fallback, where the expression reads the display.
    display: Option<Option<(f32, f32)>>,
}

impl Radius {
    const fn constant(plus: f64) -> Self {
        Self {
            by: 0.,
            plus,
            least: f64::NEG_INFINITY,
            display: None,
        }
    }

    fn times(self, n: f64) -> Option<Self> {
        // A negative factor turns the least radius into a greatest one.
        (n >= 0. || self.least == f64::NEG_INFINITY).then(|| Self {
            by: self.by * n,
            plus: self.plus * n,
            least: match self.least {
                f64::NEG_INFINITY => f64::NEG_INFINITY,
                least => least * n,
            },
            ..self
        })
    }

    fn at(self, display: f64) -> f64 {
        (self.by * display + self.plus).max(self.least).max(0.)
    }
}

pub(super) fn radius(length: &Comparison) -> Option<DisplayRadius> {
    let owned;
    let node = match length.node() {
        Some(node) => node,
        None => {
            owned = length.owner_expression()?;
            &owned
        }
    };
    let radius = read(node)?;
    let bits = |n: f64| {
        let n = n as f32;
        n.is_finite().then(|| n.to_bits())
    };
    let (without, percent) = match radius.display? {
        // An undefined length makes the declaration invalid, so the corner is square.
        None => (0., false),
        Some((0., px)) => (radius.at(f64::from(px)), false),
        // A percentage has a basis only at the box, where nothing is left to add to it.
        Some((percent, _)) if matches!(node, Node::Env(_)) && percent > 0. => {
            (f64::from(percent), true)
        }
        Some(_) => return None,
    };
    Some(DisplayRadius {
        by: bits(radius.by)?,
        plus: bits(radius.plus)?,
        least: bits(radius.least.max(0.))?,
        without: bits(without)?,
        percent,
    })
}

fn read(node: &Node) -> Option<Radius> {
    Some(match node {
        Node::Value(n, Unit::Px | Unit::Number) => Radius::constant(*n),
        Node::Env(EnvTerm::DisplayCorner(fallback)) => Radius {
            by: 1.,
            display: Some(
                fallback.map(|(percent, px)| (f32::from_bits(percent), f32::from_bits(px))),
            ),
            ..Radius::constant(0.)
        },
        Node::Negate(node) => read(node)?.times(-1.)?,
        Node::Invert(node) => match read(node)? {
            Radius {
                display: None,
                plus,
                ..
            } => Radius::constant(1. / plus),
            _ => return None,
        },
        Node::Sum(nodes) => join(nodes, |radius, n| {
            Some(Radius {
                plus: radius.plus + n,
                least: radius.least + n,
                ..radius
            })
        })?,
        Node::Product(nodes) => join(nodes, Radius::times)?,
        Node::Max(nodes) => join(nodes, |radius, n| {
            Some(Radius {
                least: radius.least.max(n),
                ..radius
            })
        })?,
        _ => return None,
    })
}

/// Add the constants among `nodes` to the one operand that reads the display.
fn join(nodes: &[Node], add: impl Fn(Radius, f64) -> Option<Radius>) -> Option<Radius> {
    let mut constants = Vec::new();
    let mut display = None;
    for node in nodes {
        let radius = read(node)?;
        if radius.display.is_none() {
            constants.push(radius.plus);
        } else if display.replace(radius).is_some() {
            return None;
        }
    }
    let first = display.or_else(|| constants.pop().map(Radius::constant))?;
    let radius = constants.into_iter().try_fold(first, add)?;
    Some(match radius.display {
        Some(_) => radius,
        None => Radius::constant(radius.plus.max(radius.least)),
    })
}

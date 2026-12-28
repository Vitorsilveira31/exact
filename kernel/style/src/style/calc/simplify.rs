//! CSS Values 4 §10.10.1, "simplify a calculation tree", with the
//! information a specified value has: absolute lengths are px already, and
//! percentages, viewport units and `env()` wait for layout. Sums and products
//! hold their children in §10.13's order ([`sort`]), so equal values are
//! equal trees.

use super::{pick, EnvTerm, Node, Unit};

/// The tree `root` simplified, every NaN the one NaN: CSS writes a NaN as
/// `NaN`, whatever its sign or payload (§10.13), so the tree holds no other.
pub(super) fn simplify(root: Node) -> Node {
    let mut node = fold(root);
    canonical_in_place(&mut node);
    node
}

fn canonical_in_place(n: &mut Node) {
    match n {
        Node::Value(v, _) => {
            if v.is_nan() {
                *v = f64::NAN;
            }
        }
        Node::Env(..) => {}
        Node::Sum(c) | Node::Product(c) | Node::Min(c) | Node::Max(c) => {
            for child in c {
                canonical_in_place(child);
            }
        }
        Node::Negate(c) | Node::Invert(c) => canonical_in_place(c),
        Node::Clamp(c) => {
            for arg in c.iter_mut().flatten() {
                canonical_in_place(arg);
            }
        }
    }
}

fn fold_children(children: &mut [Node]) {
    for child in children {
        let taken = std::mem::replace(child, Node::Value(0.0, Unit::Number));
        *child = fold(taken);
    }
}

fn fold(root: Node) -> Node {
    match root {
        Node::Value(..) | Node::Env(..) => root,
        Node::Min(mut c) => {
            fold_children(&mut c);
            min_max(c, false)
        }
        Node::Max(mut c) => {
            fold_children(&mut c);
            min_max(c, true)
        }
        Node::Clamp(mut c) => {
            for arg in c.iter_mut().flatten() {
                let taken = std::mem::replace(arg, Node::Value(0.0, Unit::Number));
                *arg = fold(taken);
            }
            clamp(c)
        }
        Node::Negate(c) => negate(fold(*c)),
        Node::Invert(c) => match fold(*c) {
            // The reciprocal of a number; dividing by zero is an infinity
            Node::Value(v, Unit::Number) => Node::Value(1.0 / v, Unit::Number),
            Node::Invert(c) => *c,
            c => Node::Invert(Box::new(c)),
        },
        Node::Sum(mut c) => {
            fold_children(&mut c);
            sum(c)
        }
        Node::Product(mut c) => {
            fold_children(&mut c);
            product(c)
        }
    }
}

/// A numeric value that compares with another of its unit: a percentage
/// does not, since its basis might be negative.
fn comparable(n: &Node) -> Option<(f64, Unit)> {
    match n {
        Node::Value(v, unit) if *unit != Unit::Percent => Some((*v, *unit)),
        _ => None,
    }
}

/// A Min or Max node: its children of one comparable unit combined into the
/// first of them; one child left is the node.
fn min_max(mut children: Vec<Node>, max: bool) -> Node {
    let mut write = 0usize;
    for read in 0..children.len() {
        if let Some((v, unit)) = comparable(&children[read]) {
            if let Some(Node::Value(w, _)) = children[..write]
                .iter_mut()
                .find(|o| comparable(o).is_some_and(|(_, u)| u == unit))
            {
                *w = pick(*w, v, max);
                continue;
            }
        }
        if write != read {
            children.swap(write, read);
        }
        write += 1;
    }
    children.truncate(write);
    if children.len() == 1 {
        return children.pop().expect("one child");
    }
    if max {
        Node::Max(children)
    } else {
        Node::Min(children)
    }
}

/// A Clamp node: its result where its children are values of one
/// comparable unit (`none` taking no part), else the node.
fn clamp(c: Box<[Option<Node>; 3]>) -> Node {
    let [lo, mid, hi] = &*c;
    if let Some((mut x, unit)) = mid.as_ref().and_then(comparable) {
        if [lo, hi]
            .into_iter()
            .flatten()
            .any(|n| !matches!(n, Node::Value(_, u) if *u == unit))
        {
            return Node::Clamp(c);
        }
        if let Some((h, _)) = hi.as_ref().and_then(comparable) {
            x = pick(x, h, false);
        }
        if let Some((l, _)) = lo.as_ref().and_then(comparable) {
            x = pick(l, x, true);
        }
        return Node::Value(x, unit);
    }
    Node::Clamp(c)
}

/// A Negate node: a value negated, a negation cancelled, a sum's children
/// each negated; else the node.
pub(super) fn negate(child: Node) -> Node {
    match child {
        Node::Value(v, unit) => Node::Value(-v, unit),
        Node::Negate(c) => *c,
        Node::Sum(mut c) => {
            for item in &mut c {
                let taken = std::mem::replace(item, Node::Value(0.0, Unit::Number));
                *item = negate(taken);
            }
            sum(c)
        }
        c => Node::Negate(Box::new(c)),
    }
}

/// The unit of a calculation of a template's input and constants of that unit alone, a number
/// where they have none. With the input written out it folds to one value, so it takes that
/// value's place in a sum.
fn settled(node: &Node) -> Option<Unit> {
    let found = std::cell::Cell::new(Unit::Number);
    let foreign = |n: &Node| match n {
        Node::Value(_, unit) | Node::Env(EnvTerm::Input(unit)) if *unit != Unit::Number => {
            !matches!(found.replace(*unit), was if was == Unit::Number || was == *unit)
        }
        Node::Env(EnvTerm::Input(_)) => false,
        Node::Env(_) => true,
        _ => false,
    };
    (node.inputs() != 0 && !node.any(&foreign)).then(|| found.get())
}

/// Gather the values that a sum adds to a settled child into one child, in the order written: the
/// sum of large terms depends on it.
fn settle(children: &mut Vec<Node>) {
    let Some((live, unit)) = children
        .iter()
        .enumerate()
        .find_map(|(i, n)| Some((i, settled(n)?)))
    else {
        return;
    };
    let first = children[..live]
        .iter()
        .position(|n| matches!(n, Node::Value(_, u) if *u == unit))
        .unwrap_or(live);
    let (mut group, rest): (Vec<_>, Vec<_>) = std::mem::take(children)
        .into_iter()
        .partition(|n| matches!(n, Node::Value(_, u) if *u == unit) || settled(n) == Some(unit));
    let node = if group.len() == 1 {
        group.pop().expect("one child")
    } else {
        Node::Sum(group)
    };
    *children = rest;
    children.insert(first, node);
}

/// Let one input stand for the sum of two live terms and the values written in their unit.
/// Returns that sum in source order, each term as a written value (`false`) or the sign of a
/// live one (`true`). `None` if no sum adds the two in one unit.
pub(super) fn join_inputs(node: &mut Node) -> Option<Vec<(f64, bool)>> {
    let both = |n: &&mut Node| n.inputs() == 2;
    let inner = match node {
        Node::Value(..) | Node::Env(..) => None,
        Node::Sum(c) | Node::Product(c) | Node::Min(c) | Node::Max(c) => c.iter_mut().find(both),
        Node::Negate(c) | Node::Invert(c) => Some(&mut **c).filter(both),
        Node::Clamp(c) => c.iter_mut().flatten().find(both),
    };
    if let Some(inner) = inner {
        return join_inputs(inner);
    }
    let Node::Sum(children) = node else {
        return None;
    };
    let unit = children.iter().find_map(live_unit)?;
    let (mut terms, mut rest, mut at) = (Vec::new(), Vec::new(), None);
    for child in std::mem::take(children) {
        if sum_term(&child, unit, &mut terms) {
            at.get_or_insert(rest.len());
        } else {
            rest.push(child);
        }
    }
    let live = terms.iter().filter(|(_, live)| *live).count();
    if live != 2 || !terms.iter().all(|(value, _)| value.is_finite()) {
        return None;
    }
    rest.insert(at?, Node::Env(EnvTerm::Input(unit)));
    *node = if rest.len() == 1 {
        rest.pop().expect("one child")
    } else {
        Node::Sum(rest)
    };
    Some(terms)
}

fn live_unit(node: &Node) -> Option<Unit> {
    match node {
        Node::Env(EnvTerm::Input(unit)) => Some(*unit),
        Node::Negate(c) => live_unit(c),
        Node::Sum(c) => c.iter().find_map(live_unit),
        _ => None,
    }
}

/// Add `node` to the terms of `unit` if a sum can add it from left to right. A nested sum is
/// added before what surrounds it, so it can only come first.
fn sum_term(node: &Node, unit: Unit, terms: &mut Vec<(f64, bool)>) -> bool {
    let term = match node {
        Node::Value(value, u) if *u == unit => (*value, false),
        Node::Env(EnvTerm::Input(u)) if *u == unit => (1., true),
        Node::Negate(c) if matches!(**c, Node::Env(EnvTerm::Input(u)) if u == unit) => (-1., true),
        Node::Sum(c) if terms.is_empty() => return c.iter().all(|c| sum_term(c, unit, terms)),
        _ => return false,
    };
    terms.push(term);
    true
}

/// A Sum node: its sums' children taken in, its values of one unit added
/// into one (a zero kept: it is never simply removed), one child left the
/// child.
fn sum(mut children: Vec<Node>) -> Node {
    if children.iter().any(|c| matches!(c, Node::Sum(_))) {
        let mut flat = Vec::with_capacity(children.len());
        for child in children {
            let whole = settled(&child).is_some();
            match child {
                Node::Sum(c) if !whole => flat.extend(c),
                c => flat.push(c),
            }
        }
        children = flat;
    }
    settle(&mut children);
    let mut write = 0;
    for read in 0..children.len() {
        if let Node::Value(v, unit) = children[read] {
            if let Some(Node::Value(w, _)) = children[..write]
                .iter_mut()
                .find(|o| matches!(o, Node::Value(_, u) if *u == unit))
            {
                *w += v;
                continue;
            }
        }
        if write != read {
            children.swap(write, read);
        }
        write += 1;
    }
    children.truncate(write);
    if children.len() == 1 {
        return children.pop().expect("one child");
    }
    Node::Sum(sort(children))
}

/// A Product node: its products' children taken in and its numbers
/// multiplied into one; a number times a sum of values spread over it;
/// values alone multiplied out; one child left the child.
fn product(children: Vec<Node>) -> Node {
    let mut rest = if children.iter().any(|c| matches!(c, Node::Product(_))) {
        let mut flat = Vec::with_capacity(children.len());
        for child in children {
            match child {
                Node::Product(c) => flat.extend(c),
                c => flat.push(c),
            }
        }
        flat
    } else {
        children
    };
    let mut number: Option<f64> = None;
    rest.retain(|child| {
        if let Node::Value(v, Unit::Number) = child {
            number = Some(number.unwrap_or(1.0) * v);
            false
        } else {
            true
        }
    });
    match (number, &rest[..]) {
        (Some(k), []) => return Node::Value(k, Unit::Number),
        // A number times a sum whose children are all values
        (Some(k), [Node::Sum(c)]) if c.iter().all(|n| matches!(n, Node::Value(..))) => {
            let Some(Node::Sum(mut c)) = rest.pop() else {
                unreachable!("matched a sum");
            };
            for item in &mut c {
                if let Node::Value(v, _) = item {
                    *v *= k;
                }
            }
            return sum(c);
        }
        // Values alone: the type check leaves one unit at most among them
        (k, [Node::Value(v, unit)]) => return Node::Value(k.unwrap_or(1.0) * v, *unit),
        (None, [_]) => return rest.pop().expect("one child"),
        _ => {}
    }
    if let Some(k) = number {
        rest.push(Node::Value(k, Unit::Number));
    }
    Node::Product(sort(rest))
}

#[inline]
fn cmp_ascii_ci(a: &str, b: &str) -> std::cmp::Ordering {
    if a == b {
        return std::cmp::Ordering::Equal;
    }
    a.bytes()
        .map(|x| x.to_ascii_lowercase())
        .cmp(b.bytes().map(|x| x.to_ascii_lowercase()))
}

/// §10.13's order: the number, the percentage, the dimensions by unit
/// (ASCII, case-insensitively), then every other child as it was.
pub(super) fn sort(mut children: Vec<Node>) -> Vec<Node> {
    let value = |n: &Node| match n {
        Node::Value(_, u) => Some(*u),
        n => settled(n),
    };
    let rank = |n: &Node| match value(n) {
        Some(Unit::Number) => 0,
        Some(Unit::Percent) => 1,
        Some(_) => 2,
        None => 3,
    };
    let unit = |n: &Node| value(n).map_or("", |u| u.name());
    // A stable sort keeps the others in their order
    children.sort_by(|a, b| {
        rank(a)
            .cmp(&rank(b))
            .then_with(|| cmp_ascii_ci(unit(a), unit(b)))
    });
    children
}

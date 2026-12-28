use super::*;

#[cfg(test)]
fn test_route<'a>(name: &'a str, pattern: &'a str, params: &'a [Param<'a>]) -> Route<'a> {
    Route {
        name,
        pattern,
        params,
        places: &[Place::Main],
        contexts: &[],
        default_context: None,
        outlets: &[],
        parent: None,
        presentation: Presentation::Column,
    }
}

#[cfg(test)]
#[test]
fn overlapping_patterns_need_the_literal_first() {
    let rows = [
        test_route("one", "/fixed/:id", &ID),
        test_route("two", "/:id/fixed", &ID),
    ];
    let table = Routes::new(&rows).unwrap();
    for (url, owner) in [("/fixed/fixed", "one"), ("/other/fixed", "two")] {
        assert_eq!(table.open(url).unwrap().destination().route(), owner);
    }
    let error = Routes::new(&[rows[1].clone(), rows[0].clone()]).unwrap_err();
    assert_eq!(error.reason, Reason::Table);
    assert_eq!(error.detail, "one");
}

#[cfg(test)]
#[test]
fn disjoint_enum_captures_and_literal_backtracking_both_match() {
    let required = |name, kind| {
        [Param {
            name,
            kind,
            required: true,
        }]
    };
    let status = required("status", Kind::Enum(&["open", "closed"]));
    let kind = required("kind", Kind::Enum(&["book", "pen"]));
    let enum_rows = [
        test_route("by_status", "/items/:status", &status),
        test_route("by_kind", "/items/:kind", &kind),
    ];
    let table = Routes::new(&enum_rows).unwrap();
    let check = |table: &Routes<'_>, url: &str, route: &str, key: &str, value: Parameter| {
        let opened = table.open(url).unwrap();
        assert_eq!(opened.destination().route(), route);
        assert_eq!(opened.destination().params().get(key), Some(&value));
    };
    for (route, key, value) in [("by_status", "status", "open"), ("by_kind", "kind", "book")] {
        let path = format!("/items/{value}");
        check(&table, &path, route, key, Parameter::Enum(value.into()));
    }
    assert_eq!(table.open("/items/other").unwrap_err().reason, Reason::Type);

    let text = required("a", Kind::Text);
    let boolean = required("b", Kind::Bool);
    let bt_rows = [
        test_route("text_x", "/:a/x", &text),
        test_route("foo_bool", "/foo/:b", &boolean),
    ];
    let table = Routes::new(&bt_rows).unwrap();
    check(
        &table,
        "/foo/x",
        "text_x",
        "a",
        Parameter::Text("foo".into()),
    );
    check(&table, "/foo/true", "foo_bool", "b", Parameter::Bool(true));
}

#[cfg(all(test, debug_assertions))]
fn typed_rows<'a>(declared: &'a [(String, String)], captured: &'a [Param<'a>]) -> Vec<Route<'a>> {
    declared
        .iter()
        .map(|(name, pattern)| {
            test_route(
                name,
                pattern,
                if pattern.contains(':') { captured } else { &[] },
            )
        })
        .collect()
}

#[cfg(test)]
const ID: [Param<'static>; 1] = [Param {
    name: "id",
    kind: Kind::Text,
    required: true,
}];

#[cfg(all(test, debug_assertions))]
#[test]
fn seeded_path_index_work_refuses_pair_and_row_scans() {
    for count in [8, 64, 512] {
        let declared = (0..count)
            .map(|i| (format!("r{i}"), format!("/r{i}/:id")))
            .collect::<Vec<_>>();
        let rows = typed_rows(&declared, &ID);
        let start = std::time::Instant::now();
        let table = Routes::observed(&rows).unwrap();
        for (name, _) in &declared {
            let opened = table.open(&format!("/{name}/value")).unwrap();
            assert_eq!(opened.destination().route(), name);
        }
        let bounded = |(overlap, open)| overlap <= 3 * count && open <= 3 * count;
        let indexed = table.path_visits();
        assert!(bounded(indexed), "{count} routes visited {indexed:?}");
        println!(
            "{count} typed routes visited {indexed:?} in {:?}",
            start.elapsed()
        );

        let (mut pair_visits, mut row_visits) = (0, 0);
        for (i, row) in rows.iter().enumerate() {
            for other in &rows[..i] {
                pair_visits += 1;
                let overlap = parts(row.pattern)
                    .zip(parts(other.pattern))
                    .all(|(a, b)| a == b || a.starts_with(':') || b.starts_with(':'));
                assert!(!overlap);
            }
            let found = rows
                .iter()
                .find(|other| {
                    row_visits += 1;
                    parts(other.pattern).next() == Some(row.name)
                })
                .unwrap();
            assert_eq!(found.name, row.name);
        }
        assert!(!bounded((pair_visits, indexed.1)));
        assert!(!bounded((indexed.0, row_visits)));
        println!(
            "{count} typed routes refused {pair_visits} pair visits and {row_visits} row visits"
        );
    }
}

/// The pattern walk that follows every child at a capture, which this table replaced.
#[cfg(all(test, debug_assertions))]
fn expanded_overlap_visits(rows: &[Route<'_>]) -> usize {
    let mut index = RouteIndex::default();
    index.patterns.push(PatternNode::default());
    let mut visits = 0;
    for (i, row) in rows.iter().enumerate() {
        let parts = parts(row.pattern).collect::<Vec<_>>();
        let mut pending = vec![(0, 0)];
        while let Some((id, depth)) = pending.pop() {
            visits += 1;
            let node = &index.patterns[id];
            let Some(&part) = parts.get(depth) else {
                assert!(node.rows.is_empty(), "disjoint fixture");
                continue;
            };
            if part.starts_with(':') {
                pending.extend(node.literals.values().map(|&id| (id, depth + 1)));
            } else {
                pending.extend(node.literals.get(part).map(|&id| (id, depth + 1)));
            }
            pending.extend(node.capture.map(|id| (id, depth + 1)));
        }
        index.insert(row.pattern, i);
    }
    visits
}

#[cfg(all(test, debug_assertions))]
#[test]
fn disjoint_shapes_check_overlap_once_per_shape_in_either_order() {
    for count in [8, 64, 512] {
        let half = count / 2;
        let literal = (0..half).map(|i| (format!("a{i}"), format!("/a{i}/left")));
        let captured = (0..half).map(|i| (format!("b{i}"), format!("/:id/b{i}")));
        let orders = [
            literal.clone().chain(captured.clone()).collect::<Vec<_>>(),
            captured.chain(literal).collect::<Vec<_>>(),
        ];
        for (order, declared) in orders.iter().enumerate() {
            let rows = typed_rows(declared, &ID);
            let table = Routes::observed(&rows).unwrap();
            for (name, pattern) in declared {
                let url = pattern.replace(":id", "x");
                assert_eq!(table.open(&url).unwrap().destination().route(), name);
            }
            let (overlap, lookups) = table.path_visits();
            println!(
                "{count} disjoint routes from {}: {overlap} overlap and {lookups} lookup visits",
                declared[0].1
            );
            assert!(overlap <= 4 * count && lookups <= 4 * count);
            let ordinary = Routes::new(&rows).unwrap();
            for (_, pattern) in declared {
                ordinary.open(&pattern.replace(":id", "x")).unwrap();
            }
            assert_eq!(ordinary.path_visits(), (overlap, 0));
            let seed = expanded_overlap_visits(&rows);
            println!("{count} disjoint routes: the capture walk visits {seed}");
            // Literal rows first leave every capture to expand all of them.
            if count == 512 && order == 0 {
                assert!(seed > 4 * count, "the seed must exceed the bound");
            }
        }
    }
}

/// Visits of the shape-group check this index replaced: every earlier shape of a
/// pattern's length, whatever its literals.
#[cfg(all(test, debug_assertions))]
fn every_shape_visits(rows: &[Route<'_>]) -> usize {
    let mut seen = BTreeSet::new();
    let mut visits = 0;
    for row in rows {
        let parts = parts(row.pattern).collect::<Vec<_>>();
        let shape = Shape::from_parts(&parts);
        visits += seen
            .iter()
            .filter(|(length, _)| *length == parts.len())
            .count();
        seen.insert((parts.len(), shape));
    }
    visits
}

/// Visits of a selection that walks each literal position's candidate shapes to count them,
/// which the stored lengths replaced: the overlap check's own visits plus every shape the
/// walk passes.
#[cfg(all(test, debug_assertions))]
fn walked_selection_visits(rows: &[Route<'_>]) -> usize {
    let mut shapes = Shapes::default();
    let visits = core::cell::Cell::new(0);
    let visit = || visits.set(visits.get() + 1);
    for row in rows {
        let parts = parts(row.pattern).collect::<Vec<_>>();
        let length = parts.len();
        for at in (0..length).filter(|&at| !parts[at].starts_with(':')) {
            candidates(&shapes, length, at, parts[at], &visit).for_each(drop);
        }
        assert!(!overlaps(&mut shapes, &parts, visit));
    }
    visits.get()
}

#[cfg(all(test, debug_assertions))]
#[test]
fn disjoint_first_segments_skip_every_other_shape() {
    use std::fmt::Write;
    let names = (1..=9).map(|k| format!("c{k}")).collect::<Vec<_>>();
    for count in [8, 64, 512] {
        // Each route has its own shape after a first segment no other route shares.
        let declared = (0..count)
            .map(|i: usize| {
                let mut pattern = format!("/r{i}");
                for k in 1..=9 {
                    if i >> (k - 1) & 1 == 1 {
                        write!(pattern, "/:c{k}").unwrap();
                    } else {
                        write!(pattern, "/s{k}").unwrap();
                    }
                }
                (format!("r{i}"), pattern)
            })
            .collect::<Vec<_>>();
        let params = (0..count)
            .map(|i| {
                (1..=9)
                    .filter(|k| i >> (k - 1) & 1 == 1)
                    .map(|k| Param {
                        name: &names[k - 1],
                        kind: Kind::Text,
                        required: true,
                    })
                    .collect::<Vec<_>>()
            })
            .collect::<Vec<_>>();
        let rows = typed_rows(&declared, &[])
            .into_iter()
            .zip(&params)
            .map(|(row, params)| Route { params, ..row })
            .collect::<Vec<_>>();
        let table = Routes::observed(&rows).unwrap();
        for (name, pattern) in &declared {
            let url = pattern
                .split('/')
                .map(|part| if part.starts_with(':') { "x" } else { part })
                .collect::<Vec<_>>()
                .join("/");
            assert_eq!(table.open(&url).unwrap().destination().route(), name);
        }
        let (overlap, lookups) = table.path_visits();
        let seed = every_shape_visits(&rows);
        let walked = walked_selection_visits(&rows);
        println!("{count} disjoint first segments: {overlap} overlap and {lookups} lookup visits; every shape: {seed}; walked selection: {walked}");
        // Choosing a position reads one pair of stored lengths per literal segment, ten at
        // most here; a first segment no other route holds leaves no shape to compare. A
        // lookup visits the root and one node per segment, eleven here.
        let literals = declared
            .iter()
            .map(|(_, pattern)| pattern.split('/').filter(|p| p.starts_with(['r', 's'])))
            .map(Iterator::count)
            .sum::<usize>();
        assert_eq!(overlap, literals);
        assert!(overlap <= 14 * count && lookups <= 11 * count);
        if count == 512 {
            assert_eq!(seed, 130_816);
            assert!(seed > 14 * count, "the seed must exceed the bound");
        }
        if count >= 64 {
            assert!(
                walked > 14 * count,
                "the walked selection must exceed the bound"
            );
        }
    }
}

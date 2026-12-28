use super::*;
use crate::tags::{self, AttrTarget};
use std::{cell::Cell, time::Instant};

#[derive(Clone, Copy, Debug, PartialEq)]
pub(crate) enum Caller {
    Attr,
    CheckTag,
}

#[derive(Clone, Copy, Debug, Default)]
pub(super) struct Work {
    pub(super) lookups: usize,
    pub(super) comparisons: usize,
    full_lookups: usize,
}

thread_local! {
    // Scoped to one trial on the test thread.
    static TRIAL: Cell<Option<(Option<Caller>, Work)>> = const { Cell::new(None) };
}

pub(super) fn record(update: impl FnOnce(&mut Work)) {
    if let Some((seed, mut work)) = TRIAL.get() {
        update(&mut work);
        TRIAL.set(Some((seed, work)));
    }
}

pub(crate) fn lookup(
    caller: Caller,
    normal: fn(&str) -> Option<PropId>,
) -> fn(&str) -> Option<PropId> {
    if TRIAL.get().is_some_and(|(seed, _)| seed == Some(caller)) {
        return |name| {
            record(|work| work.full_lookups += 1);
            PropId::from_name(name).filter(|p| p.image_hint().is_some())
        };
    }
    normal
}

fn accept(work: Work, lookups: usize, hints: usize) -> Result<(), String> {
    let limit = lookups * hints;
    if work.full_lookups != 0 || work.lookups != lookups || work.comparisons > limit {
        return Err(format!(
            "{} full vocabulary lookups (limit 0), {}/{} hint lookups, {}/{} hint comparisons",
            work.full_lookups, work.lookups, lookups, work.comparisons, limit
        ));
    }
    Ok(())
}

#[test]
fn image_hint_lookup_cost_depends_only_on_hint_declarations() {
    let hints: Vec<_> = PropId::ALL
        .into_iter()
        .filter(|p| p.image_hint().is_some())
        .collect();
    for prop in PropId::ALL {
        assert_eq!(hint(prop.name()), prop.image_hint().map(|_| prop));
    }
    assert!(!hints.is_empty());
    let attr = |name: &str| Attr {
        name: name.into(),
        value: Expr::Str(String::new(), Span::default()),
        span: Span::default(),
        written: true,
    };
    let ordinary = [attr("class")];
    let hinted: Vec<_> = hints
        .iter()
        .map(|p| [attr("class"), attr(p.name())])
        .collect();
    for nodes in [8, 64] {
        for known in [false, true] {
            for caller in [Caller::Attr, Caller::CheckTag] {
                for seed in [None, Some(caller)] {
                    TRIAL.set(Some((seed, Work::default())));
                    let start = Instant::now();
                    for _ in 0..nodes {
                        match caller {
                            Caller::Attr => {
                                assert_eq!(tags::attr("class"), None);
                                if known {
                                    for &prop in &hints {
                                        assert_eq!(
                                            tags::attr(prop.name()),
                                            Some(AttrTarget::Prop(prop))
                                        );
                                    }
                                }
                            }
                            Caller::CheckTag => {
                                check_tag("column", &ordinary, None).unwrap();
                                if known {
                                    for attrs in &hinted {
                                        check_tag("image", attrs, None).unwrap();
                                        assert_eq!(
                                            check_tag("column", attrs, None).unwrap_err().id,
                                            "lower-attr-tag"
                                        );
                                    }
                                }
                            }
                        }
                    }
                    let (_, work) = TRIAL.take().unwrap();
                    let per_hint = if caller == Caller::Attr { 1 } else { 2 };
                    let lookups = nodes * (1 + usize::from(known) * hints.len() * per_hint);
                    let result = accept(work, lookups, hints.len());
                    println!(
                        "{caller:?} nodes={nodes} known={known} {work:?} limit={} ns={}",
                        lookups * hints.len(),
                        start.elapsed().as_nanos()
                    );
                    if seed.is_some() {
                        assert_eq!(work.full_lookups, lookups);
                        println!("seed {caller:?} refused: {}", result.unwrap_err());
                    } else {
                        result.unwrap();
                    }
                }
            }
        }
    }
}

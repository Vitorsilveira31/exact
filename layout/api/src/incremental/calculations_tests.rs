#![cfg(test)]

use super::*;

fn job() -> LayoutSession {
    let solvers = SolverRegistry::new(|_, _| unreachable!("no layout"));
    let mut job = LayoutReleases::default().into_job(1, 1, SimpleTree::default(), solvers);
    job.share_calculations();
    job
}

/// `max(0px, 50% + px)`.
fn at_least_zero(px: f64) -> CalcValue {
    let sum = CalcExpression {
        px,
        fraction: 0.5,
        ..Default::default()
    };
    let zero = CalcExpression::default();
    CalcValue::compare(CalcFunction::Max, vec![zero.into(), sum.into()]).unwrap()
}

fn commit(job: &mut LayoutSession) {
    while !job.commit_txn(&mut Budget::new(1)) {}
}

/// The pixels of a calculation in a box 100 px wide.
fn used(job: &LayoutSession, id: CalcId) -> f64 {
    let basis = Some(LayoutUnit::from_raw(100 * 64));
    let length = resolve_length(LengthValue::Calc(id), basis, job.tree().calc_table());
    length.unwrap().unwrap().to_f64()
}

/// The entries of the table, and those it has room for.
fn stored(job: &LayoutSession) -> (usize, usize) {
    let entries = &job.tree().calc.expressions;
    (entries.len(), entries.capacity())
}

fn padded(id: CalcId) -> BoxStyle {
    let mut style = BoxStyle::default();
    style.padding[0] = LengthValue::Calc(id);
    style
}

#[test]
fn a_calculation_keeps_its_place_until_its_last_box_leaves_it() {
    let mut job = job();
    job.begin_txn();
    let shared = job.intern_calc_value(at_least_zero(4.));
    assert_eq!(job.intern_calc_value(at_least_zero(4.)), shared);
    let [first, second] = [(); 2].map(|_| job.txn_insert(None, padded(shared)));
    commit(&mut job);
    let before = job.state_text();

    // Refused: one box takes another length and the other goes.
    job.begin_txn();
    let next = job.intern_calc_value(at_least_zero(9.));
    job.txn_set_style(first, padded(next));
    job.txn_remove_begin(second);
    while !job.txn_remove_step() {}
    assert_eq!((used(&job, shared), used(&job, next)), (54., 59.));
    while job.rollback_txn(&mut Budget::new(1)).is_none() {}
    assert_eq!(job.state_text(), before);

    // One of the two boxes leaves the length, and then the other.
    job.begin_txn();
    let next = job.intern_calc_value(at_least_zero(9.));
    job.txn_set_style(first, padded(next));
    commit(&mut job);
    assert_eq!((used(&job, shared), used(&job, next)), (54., 59.));
    job.begin_txn();
    job.txn_remove_begin(second);
    while !job.txn_remove_step() {}
    assert_ne!(job.intern_calc_value(at_least_zero(7.)), shared);
    commit(&mut job);
    let before = job.state_text();
    job.begin_txn();
    let reused = job.intern_calc_value(at_least_zero(0.));
    assert_eq!(reused, shared);
    assert_ne!(job.intern_calc_value(at_least_zero(-0.)), reused);
    assert_eq!((used(&job, reused), used(&job, next)), (50., 59.));
    while job.rollback_txn(&mut Budget::new(1)).is_none() {}
    assert_eq!(job.state_text(), before);
}

/// Every length of a style and of a text style holds its calculation. Each has its own, so
/// one that is held hides none that is not.
#[test]
fn every_length_of_a_box_holds_its_calculation() {
    use GridTrackSize::*;
    let mut job = job();
    job.begin_txn();
    let mut ids = Vec::new();
    let mut next = || {
        let id = job.intern_calc_value(at_least_zero(ids.len() as f64));
        ids.push(id);
        LengthValue::Calc(id)
    };
    let mut style = BoxStyle {
        size: [next(), next()],
        min_size: [next(), next()],
        max_size: [next(), next()],
        margin: [next(), next(), next(), next()],
        padding: [next(), next(), next(), next()],
        inset: [next(), next(), next(), next()],
        gap: [next(), next()],
        flex_basis: next(),
        ..Default::default()
    };
    style.column_style_mut().gap = next();
    style.grid.columns.push(Length(next()));
    style.grid.rows.push(FitContent(next()));
    for axis in 0..2 {
        let pair = (Length(next()), MinLength([next(), next()]));
        style.grid_container.auto_tracks[axis].push(MinMax(Box::new(pair)));
        style.grid_container.auto_repeat[axis] = Some(GridAutoRepeat {
            at: 0,
            tracks: vec![Length(next()); 65],
            fit: false,
        });
    }
    style.grid_container.flow_tolerance = GridFlowTolerance::Length(next());
    let mut text = TextStyle::default();
    text.vertical_align = VerticalAlign::Length(next());
    text.properties_mut().indent.amount = next();
    let key = job.txn_insert(None, style);
    job.txn_set_text_style(key, text);
    commit(&mut job);
    let expected: Vec<f64> = (0..ids.len()).map(|i| 50. + i as f64).collect();
    let values = |job: &LayoutSession| ids.iter().map(|&id| used(job, id)).collect::<Vec<_>>();
    assert_eq!(values(&job), expected);

    let before = job.state_text();
    job.begin_txn();
    job.txn_set_style(key, BoxStyle::default());
    job.txn_set_text_style(key, TextStyle::default());
    while job.rollback_txn(&mut Budget::new(1)).is_none() {}
    assert_eq!(job.state_text(), before);

    job.begin_txn();
    job.txn_remove_begin(key);
    while !job.txn_remove_step() {}
    commit(&mut job);
    assert_eq!(stored(&job), (0, 0));
}

/// A job that has shared none stores calculations for good. Once no box uses a shared one,
/// the commit leaves those alone and frees the room the others took.
#[test]
fn a_commit_that_releases_the_last_calculation_frees_their_room() {
    let mut job = job();
    job.tree.calc.owners = None;
    let fixed = job.intern_calc(CalcExpression::pixels(3.));
    assert_eq!(job.intern_calc(CalcExpression::pixels(3.)), fixed);
    let before = job.state_text();
    job.begin_txn();
    job.intern_calc(CalcExpression::pixels(5.));
    while job.rollback_txn(&mut Budget::new(1)).is_none() {}
    assert_eq!(job.state_text(), before);

    job.share_calculations();
    job.begin_txn();
    let keys: Vec<_> = (0..500)
        .map(|px| {
            let id = job.intern_calc_value(at_least_zero(f64::from(px)));
            job.txn_insert(None, padded(id))
        })
        .collect();
    commit(&mut job);
    assert!(stored(&job).0 > 500);
    job.begin_txn();
    for key in keys {
        job.txn_set_style(key, BoxStyle::default());
    }
    commit(&mut job);
    assert_eq!(stored(&job), (1, 1));
    assert!(!job.state_text().contains("calculation users"));
    assert_eq!(used(&job, fixed), 3.);
}

#[test]
fn an_adjusted_comparison_holds_the_one_it_adjusts() {
    let mut job = job();
    job.begin_txn();
    let root = LengthValue::Calc(job.intern_calc_value(at_least_zero(4.)));
    let added = LayoutUnit::from_raw(12 * 64);
    let sum = job.add_length(root, added, LayoutUnit::ZERO);
    assert_eq!(job.add_length(root, added, LayoutUnit::ZERO), sum);
    let mut style = BoxStyle::default();
    style.padding[0] = sum;
    let key = job.txn_insert(None, style);
    commit(&mut job);
    let LengthValue::Calc(sum) = sum else {
        panic!("a percentage stays in the sum")
    };

    let before = job.state_text();
    job.begin_txn();
    job.intern_calc_value(at_least_zero(90.));
    assert_eq!(used(&job, sum), 66.);
    while job.rollback_txn(&mut Budget::new(1)).is_none() {}
    assert_eq!(job.state_text(), before);

    job.begin_txn();
    job.txn_set_style(key, BoxStyle::default());
    commit(&mut job);
    assert_eq!(stored(&job), (0, 0));
}

/// An edit made outside a turn can copy a length, which nothing then counts.
#[test]
fn an_edit_outside_a_turn_keeps_the_calculations_it_can_copy() {
    let mut job = job();
    let fixed = job.intern_calc_value(at_least_zero(1.));
    job.begin_txn();
    let id = job.intern_calc_value(at_least_zero(4.));
    let key = job.txn_insert(None, padded(id));
    let other = job.txn_insert(None, BoxStyle::default());
    commit(&mut job);
    let edit = move |tree: &mut SimpleTree| tree.set_style(other, padded(id));
    assert_eq!(job.write(edit), WriteDisposition::Applied);
    job.begin_txn();
    job.txn_remove_begin(key);
    while !job.txn_remove_step() {}
    commit(&mut job);
    job.begin_txn();
    assert_ne!(job.intern_calc_value(at_least_zero(8.)), id);
    commit(&mut job);
    assert_eq!((used(&job, fixed), used(&job, id)), (51., 54.));
}

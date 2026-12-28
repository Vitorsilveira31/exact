//! A dynamic parse pass borrows one immutable plan. Keep its table for the
//! pass, but bind it only during the row setter, just as for a single parse.
use exact_kernel_style::style::theme;
use exact_plan::Plan;
use std::cell::RefCell;

/// How the table has a colour that follows a dial.
#[derive(Clone, Copy, Default, PartialEq)]
pub(super) enum Read {
    /// At the dial's default.
    #[default]
    Default,
    /// As a mark that tells which token it is, in one of two sets that share no colour.
    #[cfg(exact_dials)]
    Mark(bool),
}

struct Batch {
    plan: *const Plan,
    /// The tuple of modes the pass reads now, and the table of each it has read.
    now: (usize, Read),
    tables: Vec<((usize, Read), theme::Table)>,
}

thread_local! {
    static ACTIVE: RefCell<Option<Batch>> = const { RefCell::new(None) };
}

pub(crate) struct Guard(Option<Batch>);

impl Drop for Guard {
    fn drop(&mut self) {
        ACTIVE.replace(self.0.take());
    }
}

pub(crate) fn enter(plan: &Plan) -> Option<Guard> {
    // Admission can call back into another plan. The pointer is only compared
    // while this borrow is live, and is never dereferenced.
    let batch = || Batch {
        plan,
        now: Default::default(),
        tables: Vec::new(),
    };
    (!ACTIVE.with_borrow(|active| active.as_ref().is_some_and(|b| std::ptr::eq(b.plan, plan))))
        .then(|| Guard(ACTIVE.replace(Some(batch()))))
}

pub(crate) fn run(plan: &Plan, parse: &mut dyn FnMut()) {
    let _guard = enter(plan);
    parse();
}

pub(crate) fn bind(plan: &Plan) -> theme::ThemeScope {
    ACTIVE.with_borrow_mut(|active| {
        let Some(batch) = active.as_mut().filter(|b| std::ptr::eq(b.plan, plan)) else {
            return theme::bind(&super::plan_theme_table(plan, 0, Read::Default));
        };
        let now = batch.now;
        let known = batch.tables.iter().position(|(read, _)| *read == now);
        let at = known.unwrap_or_else(|| {
            let table = super::plan_theme_table(plan, now.0, now.1);
            batch.tables.push((now, table));
            batch.tables.len() - 1
        });
        theme::bind(&batch.tables[at].1)
    })
}

/// The tuple of modes that the pass over `plan` reads now, and how it reads a dial.
#[cfg(exact_dials)]
pub(super) fn now(plan: &Plan) -> (usize, Read) {
    ACTIVE.with_borrow(|active| {
        let batch = active.as_ref().filter(|b| std::ptr::eq(b.plan, plan));
        batch.map_or_else(Default::default, |batch| batch.now)
    })
}

/// Parse with each colour as `tuple` has it.
#[cfg(exact_theme_modes)]
pub(super) fn at<R>(plan: &Plan, tuple: usize, read: Read, parse: impl FnOnce() -> R) -> R {
    struct Restore;
    impl Drop for Restore {
        fn drop(&mut self) {
            ACTIVE.with_borrow_mut(|active| {
                if let Some(batch) = active {
                    batch.now = Default::default();
                }
            });
        }
    }
    let _guard = enter(plan);
    ACTIVE.with_borrow_mut(|active| active.as_mut().expect("the pass above").now = (tuple, read));
    let _restore = Restore;
    parse()
}

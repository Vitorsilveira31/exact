//! The list edits of the generated sequences.
use super::*;

/// Generation: a list edit by a named rule, applied to `basis`.
pub(super) fn edit(
    rng: &mut Rng,
    basis: &[Row],
    ids: &mut i64,
    trap: bool,
) -> (Vec<Row>, &'static str) {
    const WORDS: [&str; 8] = ["a", "bb", "note", "row", "long title", "x y z", "q", "kept"];
    let title = |rng: &mut Rng| {
        let w = WORDS[rng.below(WORDS.len())];
        let n = rng.below(1000);
        match rng.chance(5) {
            true => format!(
                "{w} {} {n}",
                "wraps across the row ".repeat(1 + rng.below(3))
            ),
            false => format!("{w} {n}"),
        }
    };
    let mut fresh = |rng: &mut Rng| {
        *ids += 1;
        (*ids, title(rng))
    };
    let mut rows = basis.to_vec();
    let n = rows.len();
    let pick = match trap && rng.chance(25) {
        true => 18,
        false => rng.below(19),
    };
    let rule = match pick {
        0 | 1 => {
            let at = rng.below(n + 1);
            rows.insert(at, fresh(rng));
            "insert-one"
        }
        2 => {
            for _ in 0..2 + rng.below(6) {
                let at = rng.below(rows.len() + 1);
                rows.insert(at, fresh(rng));
            }
            "insert-many"
        }
        3 | 4 if n > 0 => {
            rows.remove(rng.below(n));
            "remove-one"
        }
        5 if n > 0 => {
            for _ in 0..1 + rng.below(n) {
                if !rows.is_empty() {
                    rows.remove(rng.below(rows.len()));
                }
            }
            "remove-many"
        }
        6 => {
            rows.clear();
            "remove-all"
        }
        7 | 8 if n > 1 => {
            let r = rows.remove(rng.below(n));
            rows.insert(rng.below(n), r);
            "move-one"
        }
        9 if n > 2 => {
            for _ in 0..2 + rng.below(4) {
                let r = rows.remove(rng.below(n));
                rows.insert(rng.below(n), r);
            }
            "move-many"
        }
        10 if n > 1 => {
            rows.reverse();
            "reverse"
        }
        11 if n > 1 => {
            for i in (1..n).rev() {
                rows.swap(i, rng.below(i + 1));
            }
            "shuffle"
        }
        12 | 13 if n > 0 => {
            let i = rng.below(n);
            rows[i].1 = title(rng);
            "change-one"
        }
        14 if n > 0 => {
            for _ in 0..1 + rng.below(n) {
                let i = rng.below(n);
                rows[i].1 = title(rng);
            }
            "change-many"
        }
        15 => {
            for r in rows.iter_mut() {
                r.1 = title(rng);
            }
            "change-all"
        }
        16 => "none",
        17 => {
            // Insert, remove, move and change in one reply.
            if n > 0 {
                rows.remove(rng.below(n));
            }
            let at = rng.below(rows.len() + 1);
            rows.insert(at, fresh(rng));
            if rows.len() > 1 {
                let r = rows.remove(0);
                let at = rng.below(rows.len() + 1);
                rows.insert(at, r);
            }
            let i = rng.below(rows.len());
            rows[i].1 = title(rng);
            "mixed"
        }
        18 if trap => {
            // A real edit, then a row whose key traps: the turn is refused part-way.
            for i in 0..n {
                if rng.chance(30) {
                    rows[i].1 = title(rng);
                }
            }
            if n > 1 {
                rows.swap(0, n - 1);
            }
            let at = rng.below(n + 1);
            rows.insert(at, (fresh(rng).0, "trap".into()));
            "trap-key"
        }
        _ => {
            // `EXACT_FUZZ_BIG` makes a fresh list one of 200 to 2,000 rows.
            let big = std::env::var("EXACT_FUZZ_BIG").is_ok();
            let k = match (big, rng.chance(30)) {
                (true, _) => 200 + rng.below(1800),
                (false, true) => 20 + rng.below(60),
                (false, false) => rng.below(12),
            };
            rows = (0..k).map(|_| fresh(rng)).collect();
            "fresh"
        }
    };
    (rows, rule)
}

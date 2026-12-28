// What `Dashes.swift` reads: two fixtures and their seeds as a host's `vectors.bin`, the bound
// values of each state, and the browser's pixels.
use exact_vector::record::Dynamic;
use std::{fs, path::Path};

mod fixtures;
pub use fixtures::{DRAWING, RING};
use fixtures::{LARGE_UNITS, RING_SEEDS, SEEDS};

/// The outlines at first, then after `draw`.
const OUTLINES: [&str; 7] = [
    "M0 0H10",
    "M8 129H52M8 164H52",
    "M12 12L48 48",
    "M12 14C12 60 48 60 48 14",
    "M12 14H50M12 44H32",
    "M8 144H52M8 164H52",
    "M188 72H232V108",
];

/// The value of each bound row, in the record's order: at first, then after `draw`, `more`, `more`
/// and `clear`. An outline is its place in `OUTLINES`.
fn states(plan: &exact_plan::Plan) -> Vec<Vec<String>> {
    let (records, refusals) = exact_vector::lower::lower_plan(plan, None);
    assert!(refusals.is_empty(), "{refusals:?}");
    let state = |(progress, radius, drawn): (f32, f32, bool)| {
        let (mut paths, mut offsets) = (0, 0);
        let value = |what: Dynamic| match what {
            Dynamic::Path(_) => {
                paths += 1;
                let of = if drawn { [2 + (paths - 1) % 3, 5] } else { [0, 1] };
                of[usize::from(paths > 9)] as f32
            }
            Dynamic::Radius(_) => radius,
            Dynamic::StrokeWidth(_) => 10.0,
            Dynamic::DashOffset(_) => {
                offsets += 1;
                let of = [1.0 - progress, 100.0 - 100.0 * progress, -12.0 * progress];
                of[usize::max(offsets, 9) - 9]
            }
            other => panic!("{other:?}"),
        };
        records[0].record.rows.iter().map(|row| row.what).map(value).map(|n| n.to_string()).collect()
    };
    [(0.0, 3.0, false), (0.5, 18.0, true), (0.75, 18.0, true), (1.0, 18.0, true), (0.0, 18.0, true)].map(state).into()
}

/// The same for the ring: at first, then at each percentage of `ring.txt`. A list has the text that
/// the engine gives it, which is empty for a solid stroke.
fn ring_states(plan: &exact_plan::Plan) -> Vec<Vec<String>> {
    let (records, refusals) = exact_vector::lower::lower_plan(plan, None);
    assert!(refusals.is_empty(), "{refusals:?}");
    let state = |(percent, radius, outline): (u32, u32, u32)| {
        let mut lists = 0;
        let value = |what: Dynamic| match what {
            Dynamic::Dashes(_) => {
                lists += 1;
                let odd = format!("{} 6 9", percent / 5);
                match lists {
                    6 => format!("{percent} 1000"),
                    9 => format!("{odd} {odd}"),
                    10 if percent == 0 => String::new(),
                    10 => format!("{percent} 0"),
                    11 if percent < 25 || percent == 50 => String::new(),
                    11 => format!("{} 6", percent - 25),
                    12 => format!("{} 6", percent / 5),
                    _ => format!("{percent} 100"),
                }
            }
            Dynamic::Path(_) => outline.to_string(),
            Dynamic::Radius(_) => radius.to_string(),
            other => panic!("{other:?}"),
        };
        let row = records[0].record.rows.iter().map(|row| row.what).map(value).collect();
        assert_eq!(lists, 12);
        row
    };
    [(60, 3, 0), (0, 20, 6), (25, 20, 6), (50, 20, 6), (100, 20, 6)].map(state).into()
}

/// Writes the files that `Dashes.swift` reads and returns the number of seeds of each drawing.
pub fn write(dir: &Path) -> [usize; 2] {
    let bake = |source: &str| exact_vector::bake_uikit(&contract::compile(source).unwrap()).unwrap();
    let write = |name: String, bytes: &[u8]| fs::write(dir.join(name), bytes).unwrap();
    let drawing = |name: &str, source: &str, seeds: &[(&str, &str)], rows: Vec<Vec<String>>, pixels: &str| {
        write(format!("{name}-0"), &bake(source));
        for (i, (from, to)) in seeds.iter().enumerate() {
            assert!(source.contains(from), "{from}");
            write(format!("{name}-{}", i + 1), &bake(&source.replace(from, to)));
        }
        let rows: String = rows.into_iter().map(|row| row.join("|") + "\n").collect();
        write(format!("{name}-rows"), rows.as_bytes());
        write(format!("{name}-pixels"), pixels.as_bytes());
        seeds.len()
    };
    write("large-units".into(), &bake(LARGE_UNITS));
    for (i, d) in OUTLINES.iter().enumerate() {
        write(format!("outline{i}"), &exact_vector::lower::path_wire(d).unwrap());
    }
    let plan = |source: &str| contract::compile(source).unwrap();
    [
        drawing("strokes", DRAWING, &SEEDS, states(&plan(DRAWING)), include_str!("pixels.txt")),
        drawing("ring", RING, &RING_SEEDS, ring_states(&plan(RING)), include_str!("ring.txt")),
    ]
}

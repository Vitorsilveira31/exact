// Both fixtures in a desktop host: an app for each state, and the browser's ink for its picture.
mod fixtures;
use fixtures::{DRAWING, LARGE_UNITS, RING, RING_SEEDS, SEEDS};

/// The size of a picture, two pixels for each unit of the drawing.
pub const SIZE: (u32, u32) = (480, 360);

/// The strokes after their button `draw`.
const DRAWN: [(&str, &str); 4] = [
    ("state line = \"M0 0H10\"", "state line = \"M12 12L48 48\""),
    ("state curve = \"M0 0H10\"", "state curve = \"M12 14C12 60 48 60 48 14\""),
    ("state parts = \"M0 0H10\"", "state parts = \"M12 14H50M12 44H32\""),
    ("state radius = 3", "state radius = 18"),
];

fn change(source: &str, (from, to): (&str, &str)) -> String {
    assert_eq!(source.matches(from).count(), 1, "{from}");
    source.replacen(from, to, 1)
}

/// Compares every state with the browser's ink at the centres of squares three units wide, which is
/// `#`, `.`, or `-` near an edge. `draw` gives the blue of each pixel of an app's drawing on white.
/// Each seeded change of a fixture must differ in some state.
pub fn agrees_with_the_browser(draw: impl Fn(&str) -> Vec<u8>) {
    let differences = |name: &str, squares: &[&str], source: &str, columns: usize, rows: std::ops::Range<usize>| {
        let picture = draw(source);
        assert_eq!(picture.len(), (SIZE.0 * SIZE.1) as usize);
        let mut wrong = Vec::new();
        for (y, x) in rows.flat_map(|y| (0..columns).map(move |x| (y, x))) {
            let ink = match picture[(y * 6 + 3) * SIZE.0 as usize + x * 6 + 3] {
                0..32 => b'#',
                224.. => b'.',
                _ => b'-',
            };
            // At offset 1 the browser leaves a dot at the end of a curve, whose length it rounds.
            let browser = if name == "offset 1" && x < 60 { b'.' } else { squares[y].as_bytes()[x] };
            if browser != b'-' && browser != ink {
                wrong.push(format!("{name} at {x},{y}: {} for {}", ink as char, browser as char));
            }
        }
        wrong
    };
    let strokes = DRAWN.iter().fold(DRAWING.to_owned(), |source, &drawn| change(&source, drawn));
    for (source, seeds, pixels) in
        [(strokes, &SEEDS[..], include_str!("pixels.txt")), (RING.to_owned(), &RING_SEEDS, include_str!("ring.txt"))]
    {
        let lines: Vec<_> = pixels.lines().collect();
        let pages: Vec<_> = lines.chunks(61).map(|page| (page[0], &page[1..])).collect();
        assert_eq!(pages.len(), 4);
        let state = |name: &str| match name.split_once(' ').unwrap() {
            ("offset", offset) => {
                ("state progress = 0", format!("state progress = {}", 1.0 - offset.parse::<f32>().unwrap()))
            }
            (_, percent) => ("state percent = 0", format!("state percent = {percent}")),
        };
        for seed in 0..=seeds.len() {
            let source = if seed == 0 { source.clone() } else { source.replace(seeds[seed - 1].0, seeds[seed - 1].1) };
            let wrong: Vec<_> = pages
                .iter()
                .flat_map(|(name, squares)| {
                    let (from, to) = state(name);
                    differences(name, squares, &change(&source, (from, &to)), 80, 0..60)
                })
                .collect();
            assert_eq!(wrong.is_empty(), seed == 0, "seed {seed}: {wrong:#?}");
        }
        for (name, squares) in pages.iter().filter(|page| page.0.starts_with("offset")) {
            let offset = format!("state offset = {}", &name["offset ".len()..]);
            let source = change(LARGE_UNITS, ("state offset = 0.5", &offset));
            let wrong = differences(name, squares, &source, 20, 20..40);
            assert!(wrong.is_empty(), "large units: {wrong:#?}");
        }
    }
}

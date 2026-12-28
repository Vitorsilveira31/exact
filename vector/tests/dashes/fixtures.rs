// The two drawings that hosts compare with the browser, and changes that the comparison must notice.
pub const DRAWING: &str = include_str!("app.contract");
pub const RING: &str = include_str!("ring.contract");

/// Changes of the drawing that a comparison must notice. Each keeps the bound values in place.
pub const SEEDS: [(&str, &str); 7] = [
    ("pathLength=1 ", ""),
    ("pathLength=100", "pathLength=80"),
    ("stroke-linecap=\"round\"", "stroke-linecap=\"butt\""),
    ("stroke-linecap=\"square\"", "stroke-linecap=\"butt\""),
    ("0.35 0.15", "0.25 0.25"),
    ("stroke-dashoffset=-0.1", "stroke-dashoffset=0.1"),
    ("fill=\"#000000\"", "fill=\"none\""),
];

pub const RING_SEEDS: [(&str, &str); 4] = [
    ("r=radius pathLength=100", "r=radius pathLength=80"),
    (
        "pathLength=100 stroke-dasharray=`${percent} 100` stroke-dashoffset",
        "stroke-dasharray=`${percent} 100` stroke-dashoffset",
    ),
    ("transform=\"rotate(-90 210 30)\"", "transform=\"rotate(0 210 30)\""),
    ("fill=\"#000000\"", "fill=\"none\""),
];

/// The fixture's first curve in units 100 times larger, where the browser's own length is too rough
/// to compare with.
pub const LARGE_UNITS: &str = r##"component App:
  state offset = 0.5
  view:
    svg width=240 height=180 viewBox="0 0 2.4 1.8" fill="none" stroke="#000000" stroke-width=0.1:
      path d="M0.12 0.74C0.12 1.2 0.48 1.2 0.48 0.74" pathLength=1 stroke-dasharray=1 stroke-dashoffset=offset
"##;

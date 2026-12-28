//! Portable Android Material and `app.forma` vector symbol encoding (`LLP 1224.000` D2).
//!
//! Resolves `ImageSource.kind == 2` names through `exact_schema::symbol_path_in(..., SymbolSet::Material)`
//! and lowers SVG path strings through `exact_svg_parse` to a four-verb (`M`/`L`/`C`/`Z`) wire string
//! decoded once per unique symbol on HWUI `ExactCanvasView`.

use exact_schema::{symbol_path_in, SymbolSet};
use exact_svg_parse::{parse_d_whole, parse_view_box, Seg};
use std::fmt::Write as _;

/// Wire prefix identifying an inline pre-parsed vector symbol payload.
pub const VECTOR_PREFIX: &str = "exact-vec:";

/// What the canvas draws for `src`: the path of a symbol, or the address `s`. Only a resolved symbol
/// has the vector prefix. An address with that prefix or a leading colon gets a colon more.
pub fn source<'a>(src: &exact_scene::ImageSource, s: &'a str) -> std::borrow::Cow<'a, str> {
    if src.kind == 2 {
        encode_symbol(s)
            .unwrap_or_else(|| format!("symbol:{s}"))
            .into()
    } else if s.starts_with(VECTOR_PREFIX) || s.starts_with(':') {
        format!(":{s}").into()
    } else {
        s.into()
    }
}

/// Resolve a `symbol:` tail (canonical role, alias, `sf/<role-name>`, or `app.forma` `icon|...`)
/// into a compact `exact-vec:` payload for Android HWUI rendering, or `None` if no path exists.
pub fn encode_symbol(source: &str) -> Option<String> {
    let art = symbol_path_in(source, SymbolSet::Material)?;
    let vb = parse_view_box(art.view_box)?;
    if vb.width <= 0.0 || vb.height <= 0.0 {
        return None;
    }
    let flags: u8 = u8::from(art.filled) | (u8::from(art.even_odd) << 1);
    // Use the shortest round-tripping float text. A fixed decimal grid can
    // collapse a valid view box or a narrow path to zero before HWUI scales it.
    let mut out = format!(
        "{VECTOR_PREFIX}{},{},{},{},{flags}:",
        vb.x, vb.y, vb.width, vb.height
    );
    let header = out.len();
    for part in art.d.split(';').map(str::trim).filter(|s| !s.is_empty()) {
        for seg in parse_d_whole(part)?.0 {
            match seg {
                Seg::Move(x, y) => write!(out, "M{x},{y};"),
                Seg::Line(x, y) => write!(out, "L{x},{y};"),
                Seg::Cubic(x1, y1, x2, y2, x, y) => write!(out, "C{x1},{y1},{x2},{y2},{x},{y};"),
                Seg::Close => out.write_str("Z;"),
            }
            .ok()?;
        }
    }
    (out.len() > header).then_some(out)
}

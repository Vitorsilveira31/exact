//! @ref LLP 1121 D10 (stage 6 F) — an icon token's SVG, read at build: for
//! v1 one monochrome shape, its `<path>`s each filled under its own viewBox,
//! as a template, as the roles' paths are drawn; their `d`s travel joined by
//! `;`, which no path data holds. Each is filled nonzero, or (stage 14 C2)
//! even-odd where its `fill-rule` says so: one rule for the whole icon, so
//! paths that mix rules are no template.
//! Anything else (several colours, a gradient, an image, text, a stroke, a
//! transform, a shape that is not a path) is no template: the web may draw
//! it as the file, as Linux does; iOS, macOS and tvOS rasterize it into
//! their catalog. Other shipped targets require a template or a native source.

/// An SVG read as an icon.
#[derive(Debug, Clone, PartialEq)]
pub(crate) struct Svg {
    /// Its viewBox, as written (`0 -960 960 960`).
    pub view_box: String,
    /// Its paths' `d`, joined by `;`.
    pub path: String,
    /// Its paths are filled even-odd (every one: [`read`] refuses a mix),
    /// else nonzero.
    pub even_odd: bool,
    /// Why it is no one-colour shape, when it is not.
    pub not_template: Option<String>,
    /// What to change in the file so that it is one, beside `not_template`.
    pub fix: String,
}

/// The fix for a property a template loses.
fn fix_lost(property: &str) -> &'static str {
    match property {
        "transform" => "apply the transform to the path's coordinates and remove it (an editor's Object to Path, or SVGO's `convertTransform`, does)",
        "fill-rule" => "write `nonzero` or `evenodd`, the same on every path: a template fills its paths by one rule (for nonzero, a hole is drawn in the opposite direction to its outline; an editor's path union or Combine makes it so)",
        "opacity" | "fill-opacity" => "remove it: the host paints the shape opaque, in the text's colour",
        "display" | "visibility" => "delete the hidden element",
        _ => "remove it, cutting the shape itself instead (an editor's Intersect or Difference)",
    }
}

/// The fix for an element that is not a path.
const FIX_SHAPE: &str = "convert it to a `<path>` (an editor's Object to Path; `<rect x=\"2\" y=\"2\" width=\"20\" height=\"20\"/>` is `<path d=\"M2 2h20v20H2Z\"/>`)";

/// What an element passes its children: its fill, stroke, `color` and
/// `fill-rule`, and whether it is inside `<defs>` (or a mask, a pattern …).
type Open = (
    Option<String>,
    Option<String>,
    Option<String>,
    Option<String>,
    bool,
);

/// The fix for a template's `style` (C2, closed): a template reads only
/// its presentation attributes.
const FIX_STYLE: &str = "write the paint as attributes (`fill=\"currentColor\"`, `fill-rule=\"evenodd\"`) and drop the `style` attribute or the `<style>` block: a template reads neither";

/// The fix for XML a template is not (a namespace, a CDATA section, a DOCTYPE).
const FIX_PLAIN: &str = "remove it: a template is plain SVG, its elements and attributes unprefixed in the root's default namespace (`xmlns=\"http://www.w3.org/2000/svg\"`), with no CDATA or DOCTYPE";

/// The fix for a presentation value a template doesn't read.
const FIX_VALUE: &str = "write `fill` as `currentColor`, `none`, `#rgb` or `#rrggbb`, and `fill-rule` as `nonzero` or `evenodd`, exactly";

/// The fix for `color`: what `currentColor` paints is the host's.
const FIX_COLOR: &str =
    "remove `color`: a template is drawn in the host's colour; write `fill=\"currentColor\"`";

/// A presentation attribute a template reads, and its value refused unless
/// it is one of the few a template takes, exactly (C2, closed): `fill` is
/// `currentColor`, `none`, `#rgb` or `#rrggbb`; `fill-rule` is `nonzero` or
/// `evenodd`; case as before, ASCII whitespace trimmed, no other character,
/// keyword (`inherit`) or function. `color` is refused whatever it says. The
/// survey behind the list: the repo's template SVGs write `fill` as
/// `currentColor` or `none` (and an avatar picture `#999`), and no
/// `fill-rule`, `color` or `black`.
fn attribute_refused(attrs: &[(&str, String)]) -> Option<(String, &'static str)> {
    attrs.iter().find_map(|(k, v)| {
        let value = v.trim_matches(|c: char| c.is_ascii_whitespace());
        let lower = value.to_ascii_lowercase();
        let hex = |h: &str| matches!(h.len(), 3 | 6) && h.chars().all(|c| c.is_ascii_hexdigit());
        let read = match *k {
            "color" => return Some((format!("`color=\"{v}\"`"), FIX_COLOR)),
            "fill" => {
                value.is_ascii()
                    && (matches!(lower.as_str(), "currentcolor" | "none")
                        || lower.strip_prefix('#').is_some_and(hex))
            }
            "fill-rule" => value.is_ascii() && matches!(lower.as_str(), "nonzero" | "evenodd"),
            _ => true,
        };
        (!read).then(|| {
            (
                format!("`{k}=\"{v}\"`, not a value a template reads"),
                FIX_VALUE,
            )
        })
    })
}

/// A property's value on an element: its `style` declaration first, else its presentation
/// attribute (SVG's cascade). A declaration's `!important` is CSS's; a presentation attribute
/// takes no `!important` (`fill-rule="evenodd !important"` is invalid), so its value is kept whole.
fn property(attrs: &[(&str, String)], name: &str) -> Option<String> {
    // The last declaration wins, an `!important` one over any other.
    let styled = attrs
        .iter()
        .find(|(k, _)| *k == "style")
        .and_then(|(_, s)| {
            let declared = s.split(';').filter_map(|d| {
                let (k, v) = d.split_once(':')?;
                // A property's name in any case, as CSS reads it.
                (k.trim().eq_ignore_ascii_case(name)).then(|| (importance(v).0, clean(v)))
            });
            declared.fold(
                None,
                |won: Option<(bool, String)>, (important, v)| match won {
                    Some((true, _)) if !important => won,
                    _ => Some((important, v)),
                },
            )
        });
    let styled = styled.map(|(_, v)| v);
    styled.or_else(|| {
        attrs
            .iter()
            .find(|(k, _)| *k == name)
            .map(|(_, v)| v.trim().to_ascii_lowercase())
    })
}

/// A paint's value, lowercase, without `!important`.
fn clean(v: &str) -> String {
    importance(v).1
}

/// Whether a declared value is `!important`, in any case and with space after the `!` as CSS
/// reads it, and the value lowercase without it.
fn importance(v: &str) -> (bool, String) {
    let v = v.trim().to_ascii_lowercase();
    let stripped = v
        .strip_suffix("important")
        .map(str::trim_end)
        .and_then(|rest| rest.strip_suffix('!'));
    match stripped {
        Some(rest) => (true, rest.trim().to_string()),
        None => (false, v),
    }
}

/// Whether `d` is path data alone, so it travels in the source form.
fn path_data(d: &str) -> bool {
    d.chars().all(|c| {
        c.is_ascii_digit() || c.is_ascii_whitespace() || "MmZzLlHhVvCcSsQqTtAaEe.,+-".contains(c)
    })
}

/// Each reason an SVG is no template, with its fix.
type Why = Vec<(String, &'static str)>;

/// Add a reason to `why`, once.
fn note(why: &mut Why, reason: impl FnOnce() -> (String, &'static str)) {
    let (said, fix) = reason();
    if !why.iter().any(|(r, _)| *r == said) {
        why.push((said, fix));
    }
}

/// Read `text` as an icon's SVG, or why it is none.
pub(crate) fn read(text: &str) -> Result<Svg, String> {
    // Every reason it is no template, so one build names each fix.
    let (mut view_box, mut paths, mut fill, mut why) =
        (None, Vec::<String>::new(), None::<String>, Why::new());
    // Each path's fill rule after the cascade, in order: `true` even-odd.
    let mut rules: Vec<bool> = Vec::new();
    let mut stack: Vec<Open> = Vec::new();
    let tokens = exact_svg_file::xml::tokenize(text).map_err(|e| e.to_string())?;
    if tokens.has_cdata {
        note(&mut why, || {
            ("it has a CDATA section".to_string(), FIX_PLAIN)
        });
    }
    if tokens.has_doctype {
        note(&mut why, || ("it has a DOCTYPE".to_string(), FIX_PLAIN));
    }
    for event in tokens.events {
        use exact_svg_file::xml::Event;
        let (name, attrs, empty) = match &event {
            Event::Start {
                name, attrs, empty, ..
            } => (name.as_str(), attrs, *empty),
            Event::End { .. } => {
                stack.pop();
                continue;
            }
            Event::Text(_) => continue,
        };
        let attrs: Vec<(&str, String)> =
            attrs.iter().map(|(k, v)| (k.as_str(), v.clone())).collect();
        // Namespaces (C2, the last gaps): a prefixed element or attribute,
        // or any namespace declaration but the root's default SVG one, is no
        // template (`<s:style xmlns:s=…>`, `<g xmlns="…xhtml">`). No repo
        // template uses another (none writes `xlink`).
        if name.contains(':') {
            note(&mut why, || {
                (format!("its `<{name}>` has a namespace prefix"), FIX_PLAIN)
            });
        }
        for (k, v) in &attrs {
            let root_svg = stack.is_empty()
                && name == "svg"
                && *k == "xmlns"
                && v == "http://www.w3.org/2000/svg";
            if (*k == "xmlns" || k.starts_with("xmlns:")) && !root_svg {
                note(&mut why, || {
                    (format!("its `<{name}>` declares `{k}=\"{v}\"`"), FIX_PLAIN)
                });
            } else if k.contains(':') && !k.starts_with("xmlns:") {
                note(&mut why, || {
                    (
                        format!("its `<{name}>` has `{k}`, a namespaced attribute"),
                        FIX_PLAIN,
                    )
                });
            }
        }
        let (inherited_fill, inherited_stroke, inherited_color, inherited_rule, in_defs) = stack
            .last()
            .cloned()
            .unwrap_or((None, None, None, None, false));
        let fill_here = property(&attrs, "fill").or(inherited_fill);
        let stroke_here = property(&attrs, "stroke").or(inherited_stroke);
        // What `currentColor` is here: the nearest `color`; `inherit` and `currentColor` keep
        // the parent's.
        let color_here = property(&attrs, "color")
            .filter(|c| c != "inherit" && c != "currentcolor")
            .or(inherited_color);
        // Its fill rule (stage 14 C2): its own, or its parent's (`inherit`
        // keeps the parent's, as CSS reads it); nonzero at the root.
        let rule_here = property(&attrs, "fill-rule")
            .filter(|r| r != "inherit")
            .or(inherited_rule);
        let in_defs =
            in_defs || matches!(name, "defs" | "symbol" | "clipPath" | "mask" | "pattern");
        // A `<style>` block, or a `style` attribute holding more than plain declarations,
        // anywhere (in `<defs>` too: an exporter's class rules live there), is no template.
        if name == "style" {
            note(&mut why, || {
                ("it has a `<style>` block".to_string(), FIX_STYLE)
            });
        }
        // Any `style` attribute, anywhere: a template reads only its
        // presentation attributes (C2, closed).
        if attrs.iter().any(|(k, _)| *k == "style") {
            note(&mut why, || {
                (format!("its `<{name}>` has a `style`"), FIX_STYLE)
            });
        }
        // A presentation value a template reads, exactly.
        if let Some((what, fix)) = (!in_defs).then(|| attribute_refused(&attrs)).flatten() {
            note(&mut why, || (format!("its `<{name}>` has {what}"), fix));
        }
        // What a template drawn filled, by one rule, at full opacity would lose.
        if !in_defs {
            let lost = [
                "transform",
                "fill-rule",
                "opacity",
                "fill-opacity",
                "clip-path",
                "mask",
                "filter",
            ]
            .into_iter()
            .chain(["display", "visibility"])
            .find(|p| {
                property(&attrs, p).is_some_and(|v| match *p {
                    // Either rule, or the parent's (stage 14 C2); no other value.
                    "fill-rule" => !matches!(v.as_str(), "nonzero" | "evenodd" | "inherit"),
                    "opacity" | "fill-opacity" => v.parse::<f64>().map_or(true, |o| o < 1.0),
                    "display" => v == "none",
                    "visibility" => v != "visible",
                    _ => v != "none",
                })
            });
            if let Some(p) = lost {
                note(&mut why, || {
                    (format!("its `<{name}>` has a `{p}`"), fix_lost(p))
                });
            }
        }
        match name {
            // A nested viewport places and scales what it holds.
            "svg" if !stack.is_empty() => {
                note(&mut why, || {
                    (
                        "it nests an `<svg>`".to_string(),
                        "move the inner `<svg>`'s paths into the outer one, in the outer viewBox's coordinates",
                    )
                });
            }
            "svg" => {
                let attr = |a: &str| attrs.iter().find(|(k, _)| *k == a).map(|(_, v)| v.clone());
                view_box = attr("viewBox").or_else(|| {
                    let n = |a| attr(a).map(|v: String| v.trim_end_matches("px").to_string());
                    Some(format!("0 0 {} {}", n("width")?, n("height")?))
                });
            }
            "path" if !in_defs => {
                let d = attrs
                    .iter()
                    .find(|(k, _)| *k == "d")
                    .map(|(_, v)| v.trim().to_string())
                    .filter(|d| !d.is_empty())
                    .ok_or("a `<path>` has no `d`")?;
                if !path_data(&d) {
                    return Err("a `<path>`'s `d` is not path data".into());
                }
                let painted = fill_here.clone().unwrap_or_else(|| "black".into());
                // `currentColor` paints the element's `color`: two under two colours are two,
                // one under red is red as an explicit red fill is; with no `color` set, the
                // host's colour, as on main.
                let painted = match (painted.as_str(), &color_here) {
                    ("currentcolor", Some(color)) => color.clone(),
                    _ => painted,
                };
                if painted.starts_with("url(") {
                    note(&mut why, || {
                        (
                            "it fills with a gradient or a pattern".to_string(),
                            "fill every path with `fill=\"currentColor\"`: the host paints it in the text's colour",
                        )
                    });
                }
                // A colour with its own alpha (`rgba()`, `#rrggbbaa`) is no opaque template.
                let hex = painted.strip_prefix('#').map_or(0, str::len);
                if painted.contains('/')
                    || painted.starts_with("rgba")
                    || painted.starts_with("hsla")
                    || painted == "transparent"
                    || hex == 4
                    || hex == 8
                {
                    note(&mut why, || {
                        (
                            "it fills in a translucent colour".to_string(),
                            "fill with `fill=\"currentColor\"`: the host paints it in the text's colour, opaque",
                        )
                    });
                }
                // An outline icon: its lines are strokes, which a template does not draw.
                let outline = "outline the stroke into a filled path and remove the `stroke` (Inkscape's Path > Stroke to Path, Figma's and Illustrator's Outline Stroke)";
                if stroke_here.as_deref().is_some_and(|s| s != "none") {
                    note(&mut why, || ("it has a stroke".to_string(), outline));
                }
                if painted == "none" {
                    note(&mut why, || ("a path is not filled".to_string(), outline));
                } else if fill.as_ref().is_some_and(|f| *f != painted) {
                    note(&mut why, || {
                        (
                            "it fills in more than one colour".to_string(),
                            "fill every path in the same colour: the host paints the whole shape in one",
                        )
                    });
                } else {
                    fill = Some(painted);
                }
                paths.push(d);
                rules.push(rule_here.as_deref() == Some("evenodd"));
            }
            "path" | "g" | "title" | "desc" | "defs" | "metadata" | "style" => {}
            _ if in_defs => {}
            other => {
                note(&mut why, || {
                    (format!("it has a `<{other}>`, not only paths"), FIX_SHAPE)
                });
            }
        }
        if !empty {
            stack.push((fill_here, stroke_here, color_here, rule_here, in_defs));
        }
    }
    let view_box = view_box.ok_or("it has no `<svg>` with a viewBox (or a width and height)")?;
    let numbers: Vec<f64> = view_box
        .split([' ', ','])
        .filter(|s| !s.is_empty())
        .map(str::parse)
        .collect::<Result<_, _>>()
        .map_err(|_| format!("its viewBox `{view_box}` is not four numbers"))?;
    if numbers.len() != 4 || numbers[2] <= 0.0 || numbers[3] <= 0.0 {
        return Err(format!(
            "its viewBox `{view_box}` is not four numbers, a positive size"
        ));
    }
    if paths.is_empty() && why.is_empty() {
        return Err("it has no `<path>`".into());
    }
    // One rule for the icon: paths that mix them are named, by their place in the file.
    let even_odd = rules.first().copied().unwrap_or(false);
    if rules.iter().any(|r| *r != even_odd) {
        let named = |odd: bool| {
            rules
                .iter()
                .enumerate()
                .filter(|(_, r)| **r == odd)
                .map(|(i, _)| (i + 1).to_string())
                .collect::<Vec<_>>()
                .join(", ")
        };
        let (odd, nonzero) = (named(true), named(false));
        // Numbered among the drawn paths, excluding those inside `<defs>`.
        note(&mut why, || {
            (
                format!("its paths mix fill rules (evenodd: drawn path {odd}; nonzero: drawn path {nonzero})"),
                "give every path the same `fill-rule`, or none (nonzero): a template fills its paths by one rule",
            )
        });
    }
    let mut fixes: Vec<&str> = Vec::new();
    for (_, fix) in &why {
        if !fixes.contains(fix) {
            fixes.push(fix);
        }
    }
    Ok(Svg {
        view_box: numbers
            .iter()
            .map(|n| exact_num::Shortest(*n).to_string())
            .collect::<Vec<_>>()
            .join(" "),
        path: paths.join(";"),
        even_odd,
        fix: fixes.join("; "),
        not_template: (!why.is_empty()).then(|| {
            why.into_iter()
                .map(|(r, _)| r)
                .collect::<Vec<_>>()
                .join("; ")
        }),
    })
}

#[cfg(test)]
#[path = "icon_svg_tests.rs"]
mod tests;

//! Lays out a widget's plan once, for the `RemoteViews` that the launcher draws (LLP 1126.000
//! D16). `exact.android.WidgetNative` loads this library, and only an app with a home screen
//! widget has it. The scene has every row that a widget reads only with these three. Backgrounds
//! also need `exact_android_canvas`, and `exact_background_layers` for more than one linear gradient.
#![cfg(all(exact_native, exact_typography, exact_canvas_images))]

use exact_core_engine::{CoreEngine, HostInputs};
use exact_core_plan::StyleColumn;
use exact_engine_api::{Engine, Measurement, Metrics, StyledPlatform, Verdict, Viewport};
use exact_plan::input::PlanInput;
use exact_scene::text::{AxisOffer, ResolvedStyle, WhiteSpace};
use exact_scene::{ColourRole, Kind, Role, Snapshot};
use exact_schema::{Direction, TextAlign};

#[path = "../../hybrid/src/gradient_layers.rs"]
mod gradient_layers;
#[cfg(target_os = "android")]
mod jni;
#[path = "../../hybrid/src/symbols.rs"]
mod symbols;

/// The number of texts that [`frame`] gives for each item.
pub const FIELDS: usize = 34;

/// The field with the number of items in a box, itself included.
const COUNT: usize = 32;

/// The most faded boxes in each other. `RemoteViews` nests ten views at most, and four are taken by
/// the sizes, the ground, a hidden box and what it holds.
const FADES: usize = 6;

/// The first of the fields that only a text has, and the first after them.
const TEXT: usize = 13;
const LOOK: usize = 25;

/// The platform's text layout. `lines` is the most lines that show, or 0 for all of them.
pub trait Lines: 'static {
    fn measure(&self, text: &str, style: &ResolvedStyle, width: f32, lines: u32) -> Metrics;
}

/// When the widget shows, in Unix milliseconds, and the minutes that its zone is ahead of UTC.
#[derive(Clone, Copy)]
pub struct Moment {
    pub unix_ms: f64,
    pub offset: f64,
}

/// A widget asks for no data and edits no text. Its links read the app's routes.
type Frame = CoreEngine<false, false, true>;

struct Platform<L>(L);

fn collapsed(text: &str) -> String {
    text.split_ascii_whitespace().collect::<Vec<_>>().join(" ")
}

impl<L: Lines> StyledPlatform for Platform<L> {
    fn measure(&self, request: &Measurement<'_>) -> Metrics {
        // The check admits a `text` in one style alone.
        let (text, style) = match request.runs.first() {
            Some(run) => (collapsed(&run.text), run.style),
            None => (String::new(), request.paragraph.strut),
        };
        let wraps = request.paragraph.white_space == WhiteSpace::Normal;
        let lines = if wraps {
            request.paragraph.line_clamp
        } else {
            1
        };
        let line = |text: &str| self.0.measure(text, &style, f32::INFINITY, 1);
        match request.width {
            AxisOffer::Definite(width) if lines == 1 => {
                let line = line(&text);
                Metrics::new(line.width.min(width.max(0.)), line.height, line.baseline)
            }
            AxisOffer::Definite(width) => self.0.measure(&text, &style, width.max(0.), lines),
            AxisOffer::MinContent if wraps => {
                let words = text.split(' ').map(line);
                let widest = words.reduce(|a, b| if a.width < b.width { b } else { a });
                widest.unwrap_or_else(|| line(""))
            }
            _ => line(&text),
        }
    }
}

/// Android packs a colour with its alpha first.
fn argb(rgba: u32) -> String {
    (rgba.rotate_right(8) as i32).to_string()
}

/// A light and a dark colour. A role takes the colours that an app has without the palette of the
/// wallpaper.
fn pair([light, dark]: [u32; 2], role: ColourRole) -> [u32; 2] {
    let role = (role as u32)
        .checked_sub(1)
        .and_then(|id| exact_schema::metrics::role_of(id as u8));
    role.map_or([light, dark], |role| {
        [role.neutral_light, role.neutral_dark]
    })
}

fn joined(values: impl IntoIterator<Item = impl ToString>) -> String {
    let values: Vec<_> = values.into_iter().map(|v| v.to_string()).collect();
    values.join(" ")
}

/// The layers of a gradient in hexadecimal, or nothing for a box without one.
fn gradient(row: Option<&exact_scene::LinearGradient>, dark: bool) -> String {
    let mut bytes = Vec::new();
    if let Some(row) = row {
        gradient_layers::encode(&mut bytes, row, dark);
    }
    bytes.iter().map(|byte| format!("{byte:02x}")).collect()
}

/// The left edge is 0, the centre 1 and the right edge 2. A text without an alignment follows its
/// direction.
fn alignment(stored: u32, direction: u32) -> u32 {
    let direction =
        [Direction::Ltr, Direction::Rtl][usize::from(direction == Direction::Rtl as u32 + 1)];
    let align = TextAlign::from_wire(stored.wrapping_sub(1) as u8).unwrap_or_default();
    match align.physical(direction) {
        TextAlign::Center => 1,
        TextAlign::Right => 2,
        _ => 0,
    }
}

/// Lay out `plan` in a box of `size`, whose texts have `font` points unless they say otherwise,
/// with the `props` that the app saved or else those of `preview`, and with the person's `choices`,
/// if the widget has some, as [`exact_plan_observe::restore_choices`] reads them. Gives [`FIELDS`]
/// texts for each box, in the order that they are drawn, which `WidgetItem` in
/// `widget/WidgetViews.kt` reads.
pub fn frame(
    plan: &[u8],
    props: Option<&str>,
    choices: Option<&str>,
    size: Viewport,
    moment: Moment,
    lines: impl Lines,
) -> Result<Vec<String>, String> {
    let input = PlanInput::decode_product::<{ exact_plan::table_id::ALL_MASK }, false>(plan)
        .map_err(|e| e.to_string())?;
    let input = input.for_page_target("android")?;
    let host = HostInputs {
        viewport: size,
        platform: Box::new(Platform(lines)),
        column: StyleColumn::Web,
    };
    let mut engine = Frame::product(input, 1, host, exact_core_link::ANDROID_STYLES)?;
    let turn = |verdict: Verdict| match verdict {
        Verdict::Accepted | Verdict::Idle => Ok(()),
        verdict => Err(format!("the widget's plan refused a turn: {verdict:?}")),
    };
    turn(engine.set_time(moment.unix_ms - engine.now_ms(), moment.offset))?;
    engine.open("/").map_err(|e| format!("{e:?}"))?;
    let mut states = Vec::new();
    if let Some(props) = props {
        let props = exact_plan_observe::restore_snapshot(engine.plan(), props.as_bytes())?;
        states.push(props);
    }
    if let Some(choices) = choices {
        let defaults = engine.slot_by_name("snapshot_configuration");
        let choices = exact_plan_observe::restore_choices(engine.plan(), defaults, choices)?;
        states.push(choices);
    }
    if !states.is_empty() {
        turn(engine.settle_root_state(states))?;
    }
    let mut scene = Snapshot::default();
    while let Some(revision) = engine.take_revision()? {
        let refused = scene.apply(&revision);
        refused.map_err(|why| format!("the widget's scene is refused: {why:?}"))?;
    }
    let mut out = Vec::new();
    for root in scene.roots() {
        visit(
            &engine,
            &scene,
            *root,
            Around::default(),
            size.font,
            &mut out,
        )?;
    }
    Ok(out)
}

/// What the boxes around a box give it.
#[derive(Clone, Copy, Default)]
struct Around {
    origin: (f32, f32),
    hidden: bool,
    fades: usize,
}

fn visit(
    engine: &Frame,
    scene: &Snapshot,
    id: u32,
    around: Around,
    font: f32,
    out: &mut Vec<String>,
) -> Result<(), String> {
    if scene.display_none(id) {
        return Ok(());
    }
    let item = scene.item(id).ok_or("the scene lacks a child")?;
    let node = &item.node;
    let drawn = [
        Kind::Box,
        Kind::Text,
        Kind::Pressable,
        Kind::Image,
        Kind::Progress,
    ];
    if !drawn.iter().any(|kind| *kind as u32 == node.kind) {
        return Err(format!(
            "the widget does not draw a node of kind {}",
            node.kind
        ));
    }
    let (state, value) = scene
        .row::<exact_scene::Authored>(id)
        .map_or((0, 0), |(row, _)| (row.state, row.value));
    let hidden = around.hidden || state & exact_scene::state::HIDDEN != 0;
    let origin = (around.origin.0 + node.x, around.origin.1 + node.y);
    let opacity = scene
        .row::<exact_scene::Effect>(id)
        .map_or(1., |(row, _)| row.opacity);
    let fades = around.fades + usize::from(opacity < 1.);
    if fades > FADES {
        return Err(format!(
            "the widget draws at most {FADES} boxes with an `opacity` in each other"
        ));
    }
    let paint = scene.row::<exact_scene::Paint>(id).map(|(row, _)| *row);
    let paint = paint.unwrap_or_default();
    let roles = scene
        .row::<exact_scene::ColourRoles>(id)
        .map(|(row, _)| *row);
    let roles = roles.unwrap_or_default();
    let [light, dark] = pair(
        [paint.background_light, paint.background_dark],
        roles.background,
    );
    let link = scene.row::<exact_scene::Href>(id);
    let image = scene.row::<exact_scene::ImageSource>(id);
    let look = scene
        .row::<exact_scene::ImageStyle>(id)
        .map(|(row, _)| *row);
    let look = look.unwrap_or_default();
    let progress = node.kind == Kind::Progress as u32;
    let ink = match image {
        _ if progress => Some(ColourRole::AccentColor),
        // A symbol without a colour is drawn as a text without one.
        Some((source, _)) if source.kind == 2 && look.tint == 0 => Some(match roles.symbol_tint {
            ColourRole::None => ColourRole::CanvasText,
            role => role,
        }),
        _ => (look.tint != 0 || roles.tint != ColourRole::None).then_some(roles.tint),
    };
    let first = out.len();
    out.extend([
        origin.0.to_string(),
        origin.1.to_string(),
        node.width.to_string(),
        node.height.to_string(),
        argb(light),
        argb(dark),
        u32::from(hidden).to_string(),
        u32::from(scene.role(id) == Some(Role::Heading)).to_string(),
        scene.name(id).unwrap_or_default(),
        link.filter(|(row, _)| row.external == 0)
            .map_or(String::new(), |(_, to)| to.clone()),
        image.map_or(String::new(), |(row, name)| {
            symbols::source(row, name).into()
        }),
        look.fit.saturating_sub(1).to_string(),
        joined([
            paint.top_left_x,
            paint.top_left_y,
            paint.top_right_x,
            paint.top_right_y,
            paint.bottom_right_x,
            paint.bottom_right_y,
            paint.bottom_left_x,
            paint.bottom_left_y,
        ]),
    ]);
    if node.kind == Kind::Text as u32 {
        text(engine, scene, id, font, roles.text, out);
    } else {
        out.extend(std::iter::repeat_n(String::new(), LOOK - TEXT));
    }
    let sides = [
        pair([paint.top_light, paint.top_dark], roles.top),
        pair([paint.right_light, paint.right_dark], roles.right),
        pair([paint.bottom_light, paint.bottom_dark], roles.bottom),
        pair([paint.left_light, paint.left_dark], roles.left),
    ];
    let patterns = scene.row::<exact_scene::BorderPattern>(id);
    let fill = scene
        .row::<exact_scene::LinearGradient>(id)
        .map(|(row, _)| row);
    out.extend([
        joined([paint.top, paint.right, paint.bottom, paint.left]),
        joined(
            [0, 1]
                .iter()
                .flat_map(|scheme| sides.map(|side| argb(side[*scheme]))),
        ),
        // The bits above the four sides mark the accent colour.
        patterns
            .map_or(0, |(row, _)| {
                row.styles & ((1 << exact_scene::BorderPattern::ACCENT_SHIFT) - 1)
            })
            .to_string(),
        gradient(fill, false),
        gradient(fill, true),
        ink.map_or(String::new(), |role| {
            joined(pair([look.light, look.dark], role).map(argb))
        }),
        opacity.to_string(),
        String::new(),
        if progress {
            value.to_string()
        } else {
            String::new()
        },
    ]);
    // A positioned box is above the boxes beside it.
    let rank = |id: &u32| {
        scene
            .row::<exact_scene::PaintOrder>(*id)
            .map_or(0, |(row, _)| row.rank)
    };
    let mut children = item.children.clone();
    children.sort_by_key(rank);
    for child in children {
        let around = Around {
            origin,
            hidden,
            fades,
        };
        visit(engine, scene, child, around, font, out)?;
    }
    out[first + COUNT] = ((out.len() - first) / FIELDS).to_string();
    Ok(())
}

/// The scene gives no size to a text that takes the default `font`.
fn text(
    engine: &Frame,
    scene: &Snapshot,
    id: u32,
    font: f32,
    role: ColourRole,
    out: &mut Vec<String>,
) {
    let style = scene.row::<exact_scene::TextStyle>(id).map(|(row, _)| *row);
    let style = style.unwrap_or_default();
    let heading = scene.row::<exact_scene::Heading>(id).map(|(row, _)| row);
    let font = scene
        .row::<exact_scene::Font>(id)
        .map_or(font, |(row, _)| row.size);
    let colour = scene.row::<exact_scene::TextColour>(id).map(|(row, _)| row);
    let [light, dark] = pair(
        colour.map_or([0xff, u32::MAX], |row| [row.light, row.dark]),
        role,
    );
    let text = scene
        .row::<exact_scene::Text>(id)
        .map_or("", |(_, text)| text);
    let (instant, kind) = engine.live_time(id).unwrap_or((0., "text"));
    let kind = if matches!(kind, "timer" | "countdown") {
        kind
    } else {
        "text"
    };
    let nowrap = style.whitespace != WhiteSpace::Normal as u32;
    let slanted = u32::from(style.slant != 0);
    out.extend([
        kind.into(),
        collapsed(text),
        instant.to_string(),
        heading.map_or(font, |row| row.size).to_string(),
        heading.map_or(style.weight, |row| row.weight).to_string(),
        style.family.to_string(),
        // Bit 0 is italic, 1 tabular figures, 2 an underline and 3 a line through.
        (slanted | (style.numeric & 1) << 1 | (style.decoration & 3) << 2).to_string(),
        format!("{} {}", argb(light), argb(dark)),
        alignment(style.alignment, style.direction).to_string(),
        if style.line_height_set == 0 {
            0.
        } else {
            style.line_height
        }
        .to_string(),
        style.spacing.to_string(),
        if nowrap { 1 } else { style.clamp }.to_string(),
    ]);
}

#[cfg(test)]
mod tests;

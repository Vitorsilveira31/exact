//! What a window plays of `transition` and `keyframes`. It refuses the rest by name.
use super::*;
use exact_core_plan::{
    paint::{AnimEasing, AnimEntry, AnimList},
    presentation::transition_text,
    BindingKey, Declaration,
};
use exact_motion::{
    transform::TransformList, Property, Transition, TransitionProperty, Transitions,
};
use exact_plan::NodesId;

/// Refuse what the app's window has no runner for, by the part of the app that chose the window.
pub(super) fn owned(app: &App, p: &Plan, presenter: Provider, drags: bool) -> Result<(), String> {
    let window = matches!(presenter, Provider::Motion | Provider::MotionWindow(_));
    if window || !drags && !used(p) {
        return Ok(());
    }
    let part = match &app.payload {
        _ if app.regions.is_some() => "server regions",
        _ if app.world.is_some() => "a game",
        #[cfg(feature = "providers")]
        Some(Payload::Providers(_)) => "Rust packages",
        #[cfg(feature = "activities")]
        Some(Payload::Activities(_)) => "live activities",
        #[cfg(feature = "activity-queries")]
        Some(Payload::ActivityQueries(..)) => "live activities",
        #[cfg(feature = "facts")]
        Some(Payload::Facts(_)) => "build facts",
        #[cfg(feature = "signed-live")]
        Some(Payload::Live(_)) => "signed updates",
        #[cfg(feature = "queries")]
        Some(Payload::Queries(_)) => "Rust queries",
        #[cfg(feature = "script")]
        Some(Payload::DeviceScript(..)) => "a collection and app.ts",
        #[cfg(feature = "account")]
        Some(Payload::Account(_)) => "an account",
        Some(Payload::Device(_)) => "a collection",
        _ => return Ok(()),
    };
    if drags {
        return Err(no_drags(part));
    }
    Err(format!("The Linux window of an app with {part} plays no transition, animation, exit animation or transform. Remove transition, animation, -exact-exit-animation, scale, translate, rotate, transform, transform-origin and the styles of a drag timeline from its Linux entry"))
}

pub(super) fn no_drags(part: &str) -> String {
    format!("The Linux window of an app with {part} takes no gesture, no row that a drag reorders and no sheet that a drag sizes. Remove them from its Linux entry")
}

/// Opacity comes first, because it is all that a dialog plays, and color last, because only a text
/// plays it.
const PLAYED: [Property; 6] = [
    Property::Opacity,
    Property::Scale,
    Property::Translate,
    Property::Rotate,
    Property::BackgroundColor,
    Property::Color,
];

/// Styles that `transition: all` would animate elsewhere, and this host changes at once. A text
/// plays its color.
const AT_ONCE: [(StyleId, Property); 8] = [
    (StyleId::TextColor, Property::Color),
    (StyleId::Height, Property::Height),
    (StyleId::FontWeight, Property::FontWeight),
    (StyleId::BorderColorTop, Property::BorderTopColor),
    (StyleId::BorderColorRight, Property::BorderRightColor),
    (StyleId::BorderColorBottom, Property::BorderBottomColor),
    (StyleId::BorderColorLeft, Property::BorderLeftColor),
    (StyleId::TintColor, Property::TintColor),
];

/// The player reads every list from its text, also one that the shared parser refuses, such as
/// one with `steps()`. `check` has read them all by then. No window follows a scroller.
pub(super) const STYLES: exact_core_plan::StyleUnit = {
    const BASE: exact_core_plan::Links =
        exact_core_link::dynamic_window(exact_core_plan::StyleColumn::Neutral, true);
    exact_core_plan::StyleUnit {
        parse: |p, b, value| {
            let read = const { BASE.styles.unwrap().parse };
            if let Some(read) = read(p, b, value) {
                return (!exact_core_link::follows_view(&read)).then_some(read);
            }
            let text = transition_text(value)?;
            let exit = b.is_style(StyleId::ExitAnimation);
            if exit || b.is_style(StyleId::Animation) {
                return Some(Declaration::KeyframeAnims(named_by(text, exit)));
            }
            b.is_style(StyleId::Transition)
                .then_some(Declaration::Clear)
        },
        ..*BASE.styles.unwrap()
    }
};

/// Two texts need two declarations, or a change from one to the other changes nothing.
fn named_by(text: &str, exit: bool) -> AnimList {
    let entry = AnimEntry {
        name: text.to_owned().into(),
        duration_ms: 0,
        delay_ms: 0,
        iterations: 0,
        infinite: false,
        paused: false,
        direction: 0,
        fill_mode: 0,
        easing: AnimEasing::Linear,
        stops: Box::default(),
    };
    AnimList::new(Box::new([entry]), exit)
}

pub(super) fn moves(style: StyleId) -> bool {
    use StyleId::*;
    // A distance along z shows only under a perspective, which this host refuses.
    matches!(
        style,
        Scale
            | Translate
            | TranslatePercent
            | TranslateZ
            | Rotate
            | RotateAxis
            | Transform
            | TransformOrigin
            | Transition
            | Animation
            | ExitAnimation
    ) || names_drag(style)
}

/// The styles that give a drag a name and let an animation follow it.
pub(super) fn names_drag(style: StyleId) -> bool {
    use StyleId::*;
    matches!(
        style,
        DragTimeline | TimelineScope | AnimationTimeline | AnimationRange
    )
}

/// The bindings that move a box outside a gesture and outside a sheet's own height.
fn motions(
    p: &Plan,
) -> impl Iterator<Item = (NodesId, exact_plan::NodesRow, exact_plan::BindingsRow)> + '_ {
    let sheets = sheet_transitions(p).unwrap_or_default();
    let nodes = (0..).map(NodesId).zip(p.nodes.iter());
    let boxes = nodes.filter(|(_, n)| !gestured(p, n));
    boxes.flat_map(move |(id, n)| {
        // A shape draws its own list.
        let shape = NodeType::from_wire(n.node_type)
            .is_some_and(|kind| kind == NodeType::SvgGroup || kind.is_svg_shape());
        let own = |id: &exact_plan::BindingsId| {
            let style = p.binding(*id).style_id();
            !sheets.contains(&id.0)
                && style.is_some_and(|s| moves(s) && !(shape && s == StyleId::Transform))
        };
        let ids: Vec<_> = n.bindings.iter().filter(own).collect();
        ids.into_iter().map(move |own| (id, n, p.binding(own)))
    })
}

fn gestured(p: &Plan, n: &exact_plan::NodesRow) -> bool {
    n.bindings.iter().any(|id| {
        let b = p.binding(id);
        b.is_prop(PropId::Dataset) && exact_core_link::literal_gesture(p, &b).is_some()
    })
}

pub(super) fn used(p: &Plan) -> bool {
    motions(p).next().is_some()
}

fn own(p: &Plan, n: &exact_plan::NodesRow, prop: PropId) -> Option<exact_plan::BindingsRow> {
    let mut all = n.bindings.iter().map(|id| p.binding(id));
    all.find(|b| b.is_prop(prop))
}

/// What a box plays. The host places a dialog itself, so a dialog only fades.
fn played(p: &Plan, n: &exact_plan::NodesRow) -> &'static [Property] {
    let tag = own(p, n, PropId::SemanticTag);
    if tag.is_some_and(|b| b.direct_text(p) == Some("dialog")) {
        &PLAYED[..1]
    } else if NodeType::from_wire(n.node_type) == Some(NodeType::Text) {
        // Text inside another box only inherits its color.
        &PLAYED
    } else {
        &PLAYED[..5]
    }
}

/// An element that the host itself moves, opens or draws as part of another.
fn never_moves(p: &Plan, n: &exact_plan::NodesRow) -> Option<&'static str> {
    let kind = |n: &exact_plan::NodesRow| NodeType::from_wire(n.node_type);
    if kind(n).is_some_and(|k| matches!(k, NodeType::Svg | NodeType::SvgGroup) || k.is_svg_shape())
    {
        return Some("An svg or a shape inside one");
    }
    let around = exact_core_plan::enclosing_row(p, n).map(|id| p.node(id));
    if kind(n) == Some(NodeType::Text) && around.as_ref().and_then(kind) == Some(NodeType::Text) {
        return Some("Text inside a paragraph");
    }
    let sticky = n.bindings.iter().map(|id| p.binding(id)).any(|b| {
        b.is_style(StyleId::PositionType)
            && exact_core_plan::binding_closed_values(p, &b, |v| {
                (v.as_str() != Some("sticky")).then_some(())
            })
            .is_none()
    });
    let drops = exact_plan::EventKind::Reorderdrop;
    let row = around.is_some_and(|list| {
        own(p, &list, PropId::ReorderGroup).is_some() || exact_core_plan::handles(p, &list, drops)
    });
    if sticky {
        Some("A sticky box")
    } else if own(p, n, PropId::Popover).is_some() {
        Some("A popover")
    } else {
        row.then_some("A row that a drag reorders")
    }
}

/// Read each list that a declaration can give.
fn lists(
    p: &Plan,
    b: &exact_plan::BindingsRow,
    name: &str,
    mut check: impl FnMut(&str) -> Result<(), String>,
) -> Result<(), String> {
    let mut refusal = None;
    exact_core_plan::binding_closed_values(p, b, |value| {
        refusal = check(transition_text(&value)?).err();
        refusal.is_none().then_some(())
    })
    .ok_or_else(|| {
        refusal.unwrap_or_else(|| {
            format!("Linux needs a fixed {name}, or a choice between fixed ones. Write each {name} in full")
        })
    })
}

pub(super) fn check(p: &Plan) -> Result<(), String> {
    for n in p.nodes.iter().filter(|n| gestured(p, n)) {
        let played = |b: exact_plan::BindingsRow| {
            use StyleId::{Animation, ExitAnimation, Transition};
            [Transition, Animation, ExitAnimation]
                .into_iter()
                .any(|style| b.is_style(style))
        };
        if n.bindings.iter().any(|id| played(p.binding(id))) {
            return Err("A Linux box with a gesture plays no transition or animation. Put them on a box around it or inside it".into());
        }
    }
    for (id, n, b) in motions(p) {
        if b.style_id().is_some_and(names_drag) {
            continue;
        }
        let changes = |style: StyleId| {
            let mut own = n.bindings.iter().map(|id| p.binding(id));
            own.any(|b| b.is_style(style) && exact_core_plan::literal_value(p, &b).is_none())
        };
        if let Some(kind) = never_moves(p, &n) {
            return Err(format!("{kind} takes no transition, animation or transform on Linux. Put them on a box inside or around it"));
        }
        // The style sheet scales a box for a state, inside the box that the window moves.
        let scaled = || {
            let mut looks = p.looks.iter().filter(|look| look.node == id);
            looks.any(|look| {
                let mut own = look.bindings.iter().map(|row| p.binding(row));
                own.any(|b| b.is_style(StyleId::Scale))
            }) || n
                .bindings
                .iter()
                .any(|own| p.binding(own).is_style(StyleId::PressScale))
        };
        let unscaled = |name| {
            if scaled() {
                return Err(format!("Linux does not scale for :hover, :active or :focus-visible a box that has a {name}. Put the {name} on a box around it"));
            }
            Ok(())
        };
        let played = played(p, &n);
        let timed = b.is_style(StyleId::Transition) || b.is_style(StyleId::Animation);
        if played.len() == 1 && !timed {
            return Err("A dialog only fades on Linux, by a transition of opacity or by keyframes. Put an exit animation or a transform on a box inside it".into());
        }
        if b.is_style(StyleId::TransformOrigin) {
            unscaled("transform-origin")?;
        } else if b.is_style(StyleId::Transform) {
            unscaled("transform")?;
            lists(p, &b, "transform", |text| {
                TransformList::parse(text)
                    .map(|_| ())
                    .ok_or_else(|| format!("Linux cannot read the transform {text:?}"))
            })?;
        } else if b.is_style(StyleId::Transition) {
            lists(p, &b, "transition", |text| {
                transitions(
                    &Transitions::parse(text).map_err(|e| e.to_string())?,
                    played,
                    changes,
                )
            })?;
        } else if b.is_style(StyleId::Animation) || b.is_style(StyleId::ExitAnimation) {
            lists(p, &b, "animation", |text| {
                if animations(p, text, played)? {
                    unscaled("transform")?;
                }
                Ok(())
            })?;
        } else if b.is_style(StyleId::Rotate) && !exact_core_plan::presentation::turns_flat(p, &b) {
            return Err(
                "Linux turns a box about the z axis only. Remove the other axis from rotate".into(),
            );
        }
    }
    Ok(())
}

fn transitions(
    list: &Transitions,
    played: &[Property],
    changes: impl Fn(StyleId) -> bool,
) -> Result<(), String> {
    let refuse = |name: &str| {
        Err(if played.len() == 1 {
            format!("Linux plays no transition of {name} on a dialog. Name only opacity there, and put the rest on a box inside the dialog")
        } else {
            format!("Linux plays no transition of {name}. Name the properties to animate: opacity, scale, translate, rotate, transform, background-color, or color on a text")
        })
    };
    let starts = |property| list.matching(property).is_some_and(|t| t.starts());
    for entry in &list.0 {
        let named = entry.property;
        let (name, unplayed) = match named {
            TransitionProperty::All => continue,
            TransitionProperty::Property(p) => (p.name(), !played.contains(&p) && starts(p)),
            TransitionProperty::BorderColor => {
                let mut sides = AT_ONCE.iter().filter(|(_, p)| named.covers(*p));
                ("border-color", sides.any(|(_, p)| starts(*p)))
            }
            TransitionProperty::Transform if played.len() > 1 => continue,
            // The engine has no property for either.
            TransitionProperty::Filter | TransitionProperty::Transform => {
                let covers =
                    |t: &&Transition| [named, TransitionProperty::All].contains(&t.property);
                let last = list.0.iter().rfind(covers);
                (named.css_name(), last.is_some_and(|t| t.starts()))
            }
        };
        if unplayed {
            return refuse(name);
        }
    }
    let fill = (StyleId::BackgroundColor, Property::BackgroundColor);
    let mut kept = AT_ONCE.iter().chain([&fill]).filter(|(s, _)| changes(*s));
    match kept.find(|(_, property)| !played.contains(property) && starts(*property)) {
        Some((_, property)) => refuse(property.name()),
        None => Ok(()),
    }
}

/// Whether the keyframes that the list names set `transform`.
fn animations(p: &Plan, text: &str, played: &[Property]) -> Result<bool, String> {
    let list = exact_core_plan::named_animations(p, text)
        .ok_or_else(|| format!("Linux cannot read the animation {text:?}"))?;
    for animation in &list.0 {
        let mut named = animation.keyframes.properties().into_iter();
        let unplayed = named.find(|p| !played.contains(p)).map(Property::name);
        let listed =
            played.len() == 1 && animation.keyframes.0.iter().any(|f| f.transform.is_some());
        if let Some(name) = unplayed.or(listed.then_some("transform")) {
            let color = if name == Property::Color.name() {
                ", or play them on a text"
            } else {
                ""
            };
            return Err(format!(
                "Linux plays no keyframes of {name}{}. Remove it from the keyframes {:?}{color}",
                if played.len() == 1 {
                    " on a dialog"
                } else {
                    ""
                },
                animation.name
            ));
        }
    }
    let mut played = list.0.iter();
    Ok(played.any(|a| a.keyframes.transforms().next().is_some()))
}

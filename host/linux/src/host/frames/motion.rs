//! Transitions and keyframes, sampled at the session's own time.
use super::{Calls, Host, Http};
use crate::paint::{Effect, Pose};
use exact_core_plan::{
    binding_closed_values, literal_value, node_bindings,
    presentation::{planar_degrees, transition_text},
    BindingKey,
};
use exact_motion::{Animations, Change, Engine, Property, TransitionProperty, Transitions, Value};
use exact_plan::Plan;
use exact_schema::StyleId;
use std::collections::HashMap;

pub(super) struct Motion {
    engine: Engine,
    /// The transitions of each declaration that has some. `None` follows the state.
    declared: HashMap<u32, Option<Transitions>>,
    /// The nodes that declare motion, by their engine key.
    nodes: HashMap<u32, u64>,
    effects: HashMap<u32, Effect>,
}

/// Keep the two numbers of a mounted node in one key, so that a reused number starts afresh.
fn key(node: &exact_scene::Node) -> u64 {
    u64::from(node.generation) << 32 | u64::from(node.node)
}

/// The whole layout pixels that a pose only moves a box by, when they are whole in the frame too.
fn steps(pose: Pose, density: (f32, f32)) -> Option<[i16; 2]> {
    let whole = |shift: f64, density: f32| {
        let step = shift.round();
        let even = |n: f64| (n - n.round()).abs() < 1e-4;
        let fits = even(shift) && even(step * f64::from(density));
        (fits && step.abs() <= f64::from(i16::MAX)).then_some(step as i16)
    };
    let upright = pose.scale == [1.; 2] && pose.degrees % 360. == 0.;
    let [x, y] = pose.shift;
    (whole(x, density.0).filter(|_| upright))
        .zip(whole(y, density.1))
        .map(|(x, y)| [x, y])
}

/// Whether this style moves a box, or can.
pub(super) fn moves(style: StyleId) -> bool {
    use StyleId::{Animation, Rotate, Scale, Transition, Translate, TranslatePercent};
    matches!(
        style,
        Translate | TranslatePercent | Scale | Rotate | Transition | Animation
    )
}

/// Whether a frame shows this property between its two values.
pub(super) fn plays(property: Property) -> bool {
    use Property::{BackgroundColor, Opacity, Rotate, Scale, Translate};
    matches!(
        property,
        Opacity | Translate | Scale | Rotate | BackgroundColor
    )
}

/// The transitions in a value of `transition`, when a frame plays them all.
fn read(value: &exact_plan::Value) -> Result<Transitions, String> {
    let text = transition_text(value).ok_or("transition: not a text")?;
    let list = Transitions::parse(text).map_err(|why| format!("transition: {why:?}"))?;
    let played =
        |one: &TransitionProperty| matches!(one, TransitionProperty::Property(p) if plays(*p));
    match list.0.iter().map(|one| one.property).find(|one| !played(one)) {
        Some(other) => Err(format!(
            "remove transition: {}. Frames animate opacity, translate, scale, rotate and background-color, each by its name",
            other.css_name()
        )),
        None => Ok(list),
    }
}

impl Motion {
    /// Nothing for a plan in which nothing can move.
    pub fn of(plan: &Plan) -> Result<Option<Self>, String> {
        if !plan
            .bindings
            .iter()
            .any(|b| b.style_id().is_some_and(moves))
        {
            return Ok(None);
        }
        let mut declared = HashMap::new();
        for (declaration, node) in (0..).zip(plan.nodes.iter()) {
            for binding in node_bindings(plan, &node).filter(|b| b.is_style(StyleId::Transition)) {
                let mut refused = None;
                let closed = binding_closed_values(plan, &binding, |value| {
                    refused = read(&value).err();
                    refused.is_none().then_some(())
                });
                if let Some(why) = refused {
                    return Err(why);
                }
                closed.ok_or("frames need every choice of a transition written in the app")?;
                let fixed = literal_value(plan, &binding);
                declared.insert(declaration, fixed.map(|value| read(&value)).transpose()?);
            }
        }
        Ok(Some(Self {
            engine: Engine::new(),
            declared,
            nodes: HashMap::new(),
            effects: HashMap::new(),
        }))
    }

    pub fn advance(&mut self, now_ms: f64) -> Result<(), String> {
        (self.engine.advance(now_ms / 1000.)).map_err(|why| format!("motion: {why:?}"))
    }

    /// Show the end of each transition and finite animation at once, or play them again.
    pub fn still(&mut self, still: bool) {
        self.engine.set_still(still);
    }

    pub fn effect(&self, node: u32) -> Effect {
        self.effects.get(&node).copied().unwrap_or_default()
    }

    /// Read the targets of the applied revision, and say whether anything is drawn elsewhere
    /// or otherwise than before.
    /// A layout pixel is `density` pixels of the frame.
    pub fn follow<C: Calls, H: Http>(
        &mut self,
        host: &Host<C, H>,
        density: (f32, f32),
    ) -> Result<bool, String> {
        let refused = |why| format!("motion: {why:?}");
        let mut effects = HashMap::with_capacity(self.effects.len());
        let mut nodes = HashMap::with_capacity(self.nodes.len());
        let mut rest = host.snapshot.roots().to_vec();
        let closed = |id| {
            let meta = host.companion.node(id);
            let dialog = meta.filter(|m| m.semantic_tag.as_deref() == Some("dialog"));
            dialog.is_some_and(|m| {
                (m.id.as_ref()).is_none_or(|id| !host.companion.open_modals.contains(id))
            })
        };
        while let Some(item) = rest.pop().and_then(|id| host.snapshot.item(id)) {
            // As in CSS, motion starts afresh when a hidden box or a closed dialog is shown.
            if host.snapshot.display_none(item.node.node) || closed(item.node.node) {
                continue;
            }
            rest.extend(&item.children);
            let node = &item.node;
            let (id, key) = (node.node, key(node));
            let size = [node.width, node.height];
            let Some((declaration, paint)) = host.engine.painted_motion(id, size) else {
                continue;
            };
            let [px, percent] =
                [paint.translate, paint.translate_percent].map(Option::unwrap_or_default);
            let scale = paint.scale.unwrap_or([1.; 2]);
            let turn = paint.rotation.map(|r| r.transform());
            let degrees = turn.and_then(planar_degrees).unwrap_or_default();
            let [entering, _] = paint.animations;
            let transitions = self.declared.get(&declaration);
            let still = transitions.is_none() && entering.is_empty();
            let at_rest = [px, percent, scale] == [[0.; 2], [0.; 2], [1.; 2]] && degrees == 0.;
            if still && at_rest && self.nodes.get(&id) != Some(&key) {
                continue;
            }
            nodes.insert(id, key);
            let transitions = match transitions {
                Some(Some(fixed)) => fixed.clone(),
                Some(None) => host
                    .engine
                    .painted_transition(id)
                    .map_or(Ok(Transitions::default()), |value| read(&value))?,
                None => Transitions::default(),
            };
            self.engine
                .set_transitions(key, transitions)
                .map_err(refused)?;
            let palette = host.palette_at(id);
            // A playing animation keeps the colours that it started with.
            self.engine.set_node_dark(key, Some(palette.dark), false);
            let at_once = self.engine.is_still();
            let mut animations = Animations(entering.iter().map(|e| e.animation()).collect());
            if at_once {
                crate::end_at_once(&mut animations);
            }
            (self.engine.set_animations(key, &animations)).map_err(refused)?;
            let [width, height] = size.map(f64::from);
            self.engine.set_translate_box(key, Some((width, height)));
            let opacity = host.companion.node(id).map_or(1., |meta| meta.opacity);
            let fill = palette.box_paint(&host.snapshot, id);
            let fill = fill.map_or(0, |paint| paint.background_light);
            let [r, g, b, a] = fill.to_be_bytes();
            let [x, y, z, w] = [px[0], px[1], percent[0], percent[1]].map(f64::from);
            for (property, value) in [
                (Property::Opacity, Value::scalar(opacity.into())),
                (Property::Translate, Value::four(x, y, z, w)),
                (
                    Property::Scale,
                    Value::new(scale[0].into(), scale[1].into()),
                ),
                (Property::Rotate, Value::scalar(degrees.into())),
                (Property::BackgroundColor, Value::rgba8(r, g, b, a)),
            ] {
                let change = Change {
                    node: key,
                    property,
                    value,
                    velocity: None,
                };
                self.engine.observe(change).map_err(refused)?;
                if at_once {
                    // A transition that ran before stops too.
                    (self.engine.snap(key, property, value)).map_err(refused)?;
                }
            }
            let sample = |property| self.engine.sampled_value(key, property).unwrap_or_default();
            let at = sample(Property::Translate);
            let shown = u32::from_be_bytes(sample(Property::BackgroundColor).to_rgba8());
            let scale = sample(Property::Scale);
            let pose = Pose {
                shift: [at.x + at.z * width / 100., at.y + at.w * height / 100.],
                degrees: sample(Property::Rotate).x,
                scale: [scale.x, scale.y],
            };
            let whole = steps(pose, density);
            let [dx, dy] = whole.unwrap_or_default();
            let effect = Effect {
                dx,
                dy,
                pose: whole.is_none().then_some(pose),
                background: (shown != fill).then_some(shown),
                opacity: Some(sample(Property::Opacity).x as f32),
            };
            effects.insert(id, effect);
        }
        for (id, key) in &self.nodes {
            if nodes.get(id) != Some(key) {
                self.engine.remove(*key);
            }
        }
        self.nodes = nodes;
        let moved = effects != self.effects;
        self.effects = effects;
        Ok(moved)
    }
}

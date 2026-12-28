//! The look that an element takes while a pointer is over it, or while the keyboard's focus is on
//! it. The compiler accepts only literals in a `:hover` and a `:focus-visible` block, so each look
//! is read once for all mounts of its node.
use super::{
    literal_declaration, literal_token, node_bindings, Declaration, PaintField, PaintValue,
};
use crate::{vocab::StyleId, BindingKey, StyleLink};
use alloc::{boxed::Box, collections::BTreeMap, vec};
use exact_core::{scene_delta::TextNode, style_ir::StyleValue, CoreSession};
use exact_plan::{NodesId, Plan};

#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Colour {
    /// The element's text colour, under the same pointer.
    Current,
    Pair([u32; 2]),
    /// One plus the schema colour role.
    Role(u8),
}

impl Colour {
    fn of(ink: StyleValue) -> Option<Self> {
        Some(match ink {
            StyleValue::Color(c) => Self::Pair([c; 2]),
            StyleValue::ColorPair(pair) => Self::Pair(pair),
            StyleValue::ColorRole(role) => Self::Role(role),
            _ => return None,
        })
    }
}

/// The properties that a state block writes. Each replaces the element's own.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Look {
    /// The declaration of the element that is in the state.
    pub owner: u32,
    pub background: Option<Colour>,
    pub borders: [Option<Colour>; 4],
    ink: Option<StyleValue>,
    pub opacity: Option<f32>,
    pub scale: Option<[f32; 2]>,
}

/// The look of one node.
struct Held {
    /// One look, or one for each mode where a mode changes it.
    looks: Box<[Look]>,
    /// The properties whose colours follow a dial.
    #[cfg(exact_dials)]
    dialed: Box<[(Option<StyleId>, Box<crate::modes::Moded>)]>,
    /// The looks at the values that the dials last had here, for all mounts of the node.
    #[cfg(exact_dials)]
    filled: core::cell::RefCell<(Box<[u64]>, Box<[Look]>)>,
}

impl Held {
    /// The look in `mode`, at the values that the dials have.
    fn at(&self, core: &CoreSession, mode: u8) -> Option<Look> {
        let of = |looks: &[Look]| looks.get(usize::from(mode)).or(looks.first()).copied();
        #[cfg(exact_dials)]
        if !self.dialed.is_empty() {
            self.fill(&core.modes().dials);
            return of(&self.filled.borrow().1);
        }
        #[cfg(not(exact_dials))]
        let _ = core;
        of(&self.looks)
    }

    #[cfg(exact_dials)]
    fn fill(&self, dials: &[u64]) {
        let mut filled = self.filled.borrow_mut();
        if *filled.0 == *dials {
            return;
        }
        let mut looks = self.looks.clone();
        for (mode, look) in looks.iter_mut().enumerate() {
            for (id, moded) in &self.dialed {
                let value = moded.by.get(mode).or(moded.by.first());
                let dial = moded.dials.iter().find(|dial| Some(&dial.value) == value);
                if let Some(dial) = dial {
                    let declared = &moded.values[usize::from(dial.value)];
                    look.write(*id, dial.fill(declared, dials));
                }
            }
        }
        *filled = (dials.into(), looks);
    }
}

/// The looks of a plan for the two states that the engine does not hear of.
pub struct StateLooks {
    pub hover: Option<Looks>,
    /// `:focus-visible`. Android shows none.
    pub focus: Option<Looks>,
}

impl StateLooks {
    /// `None` for a plan without a look that a native host draws.
    pub fn new(p: &Plan, parse: StyleLink) -> Option<Self> {
        let hover = Looks::new(p, parse, 1);
        let focus = (!cfg!(target_os = "android")).then(|| Looks::new(p, parse, 2));
        let focus = focus.flatten();
        (hover.is_some() || focus.is_some()).then_some(Self { hover, focus })
    }

    /// Those that the plan has.
    #[cfg(exact_dials)]
    pub(crate) fn iter(&self) -> impl Iterator<Item = &Looks> {
        self.hover.iter().chain(&self.focus)
    }
}

/// The looks of a plan for one state, and which nodes stop an inherited text colour with one of
/// their own.
pub struct Looks {
    by_node: BTreeMap<u32, Held>,
    inks: bool,
}

impl Looks {
    /// `None` where no block of the state `held` writes anything that a native host draws.
    fn new(p: &Plan, parse: StyleLink, held: u8) -> Option<Self> {
        if !crate::draws_look(p, held) {
            return None;
        }
        let owner = p.look_owner();
        let mut by_node = BTreeMap::<u32, Held>::new();
        for row in p.looks.iter().filter(|row| row.held() == held) {
            let Some(NodesId(owner)) = owner(row) else {
                continue;
            };
            let bare = Look {
                owner,
                ..Look::default()
            };
            let mut looks = vec![bare];
            #[cfg(exact_dials)]
            let mut dialed = vec![];
            for id in row.bindings.iter() {
                let b = p.binding(id);
                let value = crate::literal_value(p, &b);
                let declaration = value.and_then(|v| {
                    literal_declaration(p, &v, literal_token(p, &v), |v| parse(p, &b, v))
                });
                let Some(declaration) = declaration else {
                    continue;
                };
                #[cfg(exact_theme_modes)]
                if let Declaration::Moded(moded) = &declaration {
                    if looks.len() == 1 {
                        looks = vec![looks[0]; moded.by.len()];
                    }
                    for (look, &at) in looks.iter_mut().zip(&moded.by) {
                        look.write(b.style_id(), moded.values[usize::from(at)].clone());
                    }
                    #[cfg(exact_dials)]
                    if !moded.dials.is_empty() {
                        dialed.push((b.style_id(), moded.clone()));
                    }
                    continue;
                }
                for look in &mut looks {
                    look.write(b.style_id(), declaration.clone());
                }
            }
            // A node shows one look. The block of the node itself goes before one that names it.
            let drawn = looks.iter().any(|look| *look != bare);
            if drawn && (owner == row.node.0 || !by_node.contains_key(&row.node.0)) {
                let held = Held {
                    looks: looks.into(),
                    #[cfg(exact_dials)]
                    dialed: dialed.into(),
                    #[cfg(exact_dials)]
                    filled: Default::default(),
                };
                by_node.insert(row.node.0, held);
            }
        }
        let mut looks = by_node.values().flat_map(|held| held.looks.iter());
        let inks = looks.any(|look| look.ink.is_some());
        (!by_node.is_empty()).then_some(Self { by_node, inks })
    }

    /// Each node with the dials that its look's paint follows in some mode, and its text colour.
    #[cfg(exact_dials)]
    pub(crate) fn dials(
        &self,
    ) -> impl Iterator<Item = (u32, exact_core::layout_seam::DialSet, Option<StyleValue>)> + '_
    {
        self.by_node.iter().map(|(&node, held)| {
            let dialed = held.dialed.iter().flat_map(|(_, moded)| &moded.dials);
            (
                node,
                dialed.fold(0, |set, dialed| set | dialed.set()),
                held.looks.first().and_then(|look| look.ink),
            )
        })
    }

    /// The look of the box `row` in its own mode.
    pub fn of(&self, declaration: u32, core: &CoreSession, row: &TextNode) -> Option<Look> {
        self.by_node.get(&declaration)?.at(core, mode(core, row))
    }

    /// The look whose text colour a text takes. `sites` are the text and the elements around it,
    /// from the inside out. An element that writes a `color`, and has none in a block of this state,
    /// ends the search.
    pub fn ink(
        &self,
        p: &Plan,
        core: &CoreSession,
        row: &TextNode,
        sites: impl Iterator<Item = u32>,
    ) -> Option<(&Look, Colour)> {
        if !self.inks {
            return None;
        }
        for site in sites {
            let look = self.by_node.get(&site).and_then(|held| held.looks.first());
            if let Some((look, ink)) = look.and_then(|look| Some((look, look.ink?))) {
                // Each text reads a token in its own mode.
                #[cfg(exact_theme_modes)]
                let ink = match ink {
                    StyleValue::ModeColor(token, _) => core.modes().ink(token, mode(core, row))?,
                    ink => ink,
                };
                return Some((look, Colour::of(ink)?));
            }
            // A generated wrapper has no declaration in the plan.
            let node = p.nodes.get(site as usize);
            if node.is_some_and(|n| node_bindings(p, &n).any(|b| b.is_style(StyleId::TextColor))) {
                return None;
            }
        }
        None
    }
}

/// The mode of a box, which is 0 without modes.
fn mode(core: &CoreSession, row: &TextNode) -> u8 {
    #[cfg(exact_theme_modes)]
    return (row.layout.as_ref()).map_or(core.modes().window, |layout| layout.mode);
    #[cfg(not(exact_theme_modes))]
    {
        let _ = (core, row);
        0
    }
}

impl Look {
    fn write(&mut self, id: Option<StyleId>, declaration: Declaration) {
        let op = match declaration {
            Declaration::Paint(op) => op,
            Declaration::Set(ink) if id == Some(StyleId::TextColor) => {
                self.ink = Some(ink);
                return;
            }
            // An initial value, which here undoes the element's own.
            Declaration::Clear => {
                match id {
                    Some(StyleId::BackgroundColor) => self.background = Some(Colour::Pair([0; 2])),
                    Some(StyleId::Opacity) => self.opacity = Some(1.),
                    Some(StyleId::Scale) => self.scale = Some([1.; 2]),
                    _ => {}
                }
                return;
            }
            _ => return,
        };
        let colour = match op.value {
            PaintValue::Pair(pair) | PaintValue::Accent(pair) => Some(Colour::Pair(pair)),
            PaintValue::Role(role) => Some(Colour::Role(role)),
            PaintValue::Current => Some(Colour::Current),
            _ => None,
        };
        match (op.field, op.value) {
            (PaintField::Background, _) => self.background = colour,
            (PaintField::Border(side @ 0..=3), _) => self.borders[usize::from(side)] = colour,
            (PaintField::Opacity, PaintValue::Opacity(bits)) => {
                self.opacity = Some(f32::from_bits(bits).clamp(0., 1.));
            }
            (PaintField::Scale, PaintValue::Pair(bits)) => {
                self.scale = Some(bits.map(f32::from_bits));
            }
            _ => {}
        }
    }
}

#[cfg(all(test, exact_dials))]
mod tests {
    use super::*;

    /// All mounts of a node share the looks that one step computes.
    #[test]
    fn a_look_is_computed_once_for_each_value_of_the_dial() {
        let design = "forma dials\n\ndials\n  hue: number = 295  in 0..360  step=1  runtime\n\ntheme\n  surface.bar = oklch(0.6 0.1 hue)\n";
        let source = r#"component App:
  action pick:
    setDial("hue", 120)
  view:
    column:
      :hover:
        background-color="surface.bar"
      button "120" press=pick
"#;
        let p = crate::dials::tests::compile(design, source);
        let looks = Looks::new(&p, crate::tests::DYNAMIC.styles.unwrap().parse, 1).unwrap();
        let held = looks.by_node.values().next().unwrap();
        let filled = |hue: f64| {
            held.fill(&[hue.to_bits()]);
            let filled = held.filled.borrow();
            (filled.1.as_ptr(), filled.1[0].background)
        };
        let first = filled(295.);
        assert_eq!(filled(295.), first);
        let next = filled(120.);
        assert!(next.0 != first.0 && next.1 != first.1);
    }
}

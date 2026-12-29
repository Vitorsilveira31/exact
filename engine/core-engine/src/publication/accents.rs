//! Colour roles that follow `accent-color`, for a scene that carries pairs of colours
//! (LLP 1172.023.000). A row takes the pair of the nearest `accent-color` before it is published.
use super::*;
use core::cell::Cell;
use exact_core::layout_seam::LayoutOutput;
use exact_core::style_ir::{BorderPaint, ComputedStyle};
use exact_core::SmallSort;
use exact_core_plan::paint::{
    AccentPairs, AccentUse, PaintInputs, Reader, ScopeColor, Tint, VectorColor,
};

/// The code of a plan that keeps such roles, and the nodes that show one.
pub(crate) struct Accents {
    pairs: AccentPairs,
    /// The declarations that set `accent-color`, in order.
    scopes: Box<[u32]>,
    /// Each slot with a colour that follows an accent, and the node in it.
    shown: Cell<BTreeMap<u32, SlotId>>,
}

/// A row with pairs in the place of its roles.
pub(crate) struct Accented {
    pub(crate) row: TextNode,
    ink: [u32; 2],
}

impl Accents {
    pub(crate) fn new(plan: &exact_plan::Plan, links: exact_core_plan::Links) -> Option<Self> {
        use exact_core_plan::{vocab::StyleId::AccentColor, BindingKey};
        let pairs = links.accent_pairs()?;
        let scopes: Vec<_> = (0..)
            .zip(plan.nodes.iter())
            .filter(|(_, node)| {
                (node.bindings.iter()).any(|id| plan.binding(id).is_style(AccentColor))
            })
            .map(|(id, _)| id)
            .collect();
        (!scopes.is_empty()).then(|| Self {
            pairs,
            scopes: scopes.into(),
            shown: Cell::default(),
        })
    }
}

impl Accented {
    pub(crate) fn row(&self) -> &TextNode {
        &self.row
    }

    pub(crate) fn style(&self, style: &ComputedStyle) -> Option<ComputedStyle> {
        style.text.role_ink().then(|| {
            let mut style = style.clone();
            [style.color, style.dark] = self.ink;
            style.text = style.text.with_pair();
            style
        })
    }

    /// Give the sides that the box's colour paints the pair.
    pub(crate) fn border(&self, mut border: BorderPaint) -> BorderPaint {
        let [light, dark] = self.ink;
        for (side, colour) in border.colours.iter_mut().enumerate() {
            if border.roles & 1 << side != 0 {
                *colour = (light, dark);
            }
        }
        border.roles = 0;
        border
    }
}

impl<const SELECT: u32> Sites<SELECT> {
    /// Replace the roles of a row that follow `accent-color`. The answer is the row, if the colour
    /// of its text is one of them.
    pub(crate) fn accent(
        &self,
        core: &Reader<'_>,
        row: &TextNode,
        paint: Option<&mut PaintInputs<'_>>,
    ) -> Option<Accented> {
        let accents = self.accents.as_ref()?;
        let nearest = core::cell::OnceCell::new();
        let pair = |role: u8, native: bool| {
            let (own, how) = (accents.pairs)(&self.plan, role)?;
            let nearest = nearest.get_or_init(|| {
                accents.show(row.id);
                self.nearest_accent(accents, core, row.id)
            });
            if native && how == AccentUse::SystemAccent && nearest.is_none() {
                return None;
            }
            Some((follow(own, how, *nearest), how))
        };
        if let Some(paint) = paint {
            let [background, sides @ ..] = &mut paint.roles;
            if let Some((pair, _)) = pair(*background, true) {
                (paint.background, *background) = (pair, 0);
            }
            for (role, colour) in sides.iter_mut().zip(&mut paint.borders) {
                if let Some((pair, _)) = pair(*role, false) {
                    (*colour, *role) = (Some(pair), 0);
                }
            }
            if let Some(Tint::Role(role)) = paint.tint {
                paint.tint = pair(role, false)
                    .map(|(pair, _)| Tint::Pair(pair))
                    .or(paint.tint);
            }
            for colour in [&mut paint.fill, &mut paint.stroke] {
                if let Some(VectorColor::Role(role)) = *colour {
                    *colour = pair(role, true)
                        .map(|(pair, _)| VectorColor::Pair(pair))
                        .or(*colour);
                }
            }
        }
        let layout = row.layout.filter(|l| l.text.role_ink())?;
        let drawing = cfg!(exact_host_appkit)
            && self
                .site(core, row.id)
                .is_some_and(|(kind, _)| matches!(kind, Kind::Svg | Kind::SvgPart));
        let (ink, how) = pair(layout.color as u8, drawing)?;
        let mut row = row.clone();
        // UIKit draws a symbol without a tint in the view's own, which follows the accent too.
        let native = self.uikit
            && !cfg!(exact_host_appkit)
            && how == AccentUse::Accent
            && row
                .properties
                .string(StringProperty::ImageSource)
                .is_some_and(|source| source.starts_with("symbol:"));
        if !native {
            row.layout = Some(paired(layout, ink));
        }
        Some(Accented { row, ink })
    }

    /// The colour that a part of a drawing inherits. It resolves where it is drawn, as text does.
    #[cfg(not(exact_core_no_std))]
    pub(crate) fn drawn_accent(
        &self,
        core: &Reader<'_>,
        part: SlotId,
        colour: VectorColor,
    ) -> VectorColor {
        let VectorColor::Role(role) = colour else {
            return colour;
        };
        let accents = self.accents.as_ref();
        let pair = accents.and_then(|accents| {
            let (own, how) = (accents.pairs)(&self.plan, role)?;
            accents.show(part);
            let nearest = self.nearest_accent(accents, core, part);
            (how != AccentUse::SystemAccent || nearest.is_some()).then(|| follow(own, how, nearest))
        });
        pair.map_or(colour, VectorColor::Pair)
    }

    /// The pair of the nearest `accent-color`; `None` where that is `auto` or no element sets one.
    fn nearest_accent(&self, accents: &Accents, core: &Reader<'_>, at: SlotId) -> Option<[u32; 2]> {
        let reader = core.reader();
        let mut next = Some(at);
        while let Some(row) = next.and_then(|id| reader.get(id)) {
            match self.own_accent(accents, core, &row) {
                Some(ScopeColor::Pair(pair)) => return Some(pair),
                Some(ScopeColor::Auto | ScopeColor::Role(_)) => return None,
                Some(ScopeColor::Inherit) | None => {}
            }
            next = row.layout.and_then(|l| l.parent);
        }
        None
    }

    /// The accent of an element that can set one; [`ScopeColor::Inherit`] while it does not.
    fn own_accent(
        &self,
        accents: &Accents,
        core: &Reader<'_>,
        row: &TextNode,
    ) -> Option<ScopeColor> {
        let (_, site) = self.site(core, row.id)?;
        accents.scopes.binary_search(&site.declaration).ok()?;
        let [.., width, height] = core.host_frame(row);
        let paint = core.paint(site.declaration, row, [width, height]);
        let own = paint.and_then(|paint| paint.accent_color);
        Some(own.unwrap_or(ScopeColor::Inherit))
    }

    /// Add the rows whose colours change with an `accent-color` around them, which the delta does
    /// not name. The nodes stay known in case that is refused.
    pub(crate) fn add_accented(
        &self,
        core: &Reader<'_>,
        numbers: &NodeNumbers,
        last: &Projection,
        changed: &mut Vec<TextNode>,
    ) {
        let Some(accents) = &self.accents else {
            return;
        };
        let moved: Vec<_> = changed
            .iter()
            .filter(|row| {
                self.own_accent(accents, core, row).is_some_and(|now| {
                    let node = numbers.held(row.id).map(u64::from);
                    node.is_none_or(|node| published(last, node) != Some(now))
                })
            })
            .map(|row| row.id)
            .collect();
        if moved.is_empty() {
            return;
        }
        let reader = core.reader();
        let around = |id| reader.get(id)?.layout?.parent;
        let mut shown = accents.shown.take();
        shown.retain(|_, id| {
            let Some(row) = reader.get(*id) else {
                return false;
            };
            // A node can have its slot before it is published.
            let held = last.rows.index(*id).is_some() && changed.iter().all(|r| r.id != *id);
            if held
                && core::iter::successors(Some(*id), |&at| around(at)).any(|at| moved.contains(&at))
            {
                changed.push(row);
            }
            true
        });
        accents.shown.set(shown);
        changed.small_sort_by_key(|row| row.id);
    }
}

impl Accents {
    fn show(&self, id: SlotId) {
        let mut shown = self.shown.take();
        shown.insert(id.slot, id);
        self.shown.set(shown);
    }
}

/// The accent in the last scene, where the scene has that table.
fn published(last: &Projection, node: u64) -> Option<ScopeColor> {
    #[cfg(all(exact_native, exact_scene_admission))]
    {
        use exact_scene::ScopeAccent;
        let Some((row, _)) = last.tables.sides.scopes.get(&node) else {
            return Some(ScopeColor::Inherit);
        };
        [
            (ScopeAccent::Inherit, ScopeColor::Inherit),
            (ScopeAccent::Auto, ScopeColor::Auto),
            (ScopeAccent::Rgba, ScopeColor::Pair([row.light, row.dark])),
        ]
        .into_iter()
        .find_map(|(accent, colour)| (row.accent == accent as u32).then_some(colour))
    }
    #[cfg(not(all(exact_native, exact_scene_admission)))]
    {
        let _ = (last, node);
        None
    }
}

fn paired(mut layout: LayoutOutput, [light, dark]: [u32; 2]) -> LayoutOutput {
    (layout.color, layout.dark, layout.text) = (light, dark, layout.text.with_pair());
    layout
}

/// The pair of a role in an accent, or its own where no element sets one.
fn follow(own: [u32; 2], how: AccentUse, accent: Option<[u32; 2]>) -> [u32; 2] {
    let Some(accent) = accent else {
        return own;
    };
    match how {
        AccentUse::Accent | AccentUse::SystemAccent => accent,
        AccentUse::Share(share) => {
            accent.map(|c| c & !255 | ((c & 255) * u32::from(share) + 127) / 255)
        }
        AccentUse::Ink => [0, 1].map(|dark| crate::border::contrast_ink(accent[dark], dark == 1)),
    }
}

//! What a host draws on a node while it, or an element around it, is in a state that the host
//! tracks itself, without a turn of the engine.
use super::*;
use exact_core_plan::paint::{
    hover::{Colour, Looks},
    PaintInputs,
};
use exact_scene::{motion::hover_flag as flag, HoverFeedback};

type Ink = ([u32; 2], u32);

/// `currentcolor` where no text colour is set.
#[cfg(exact_no_scene_colours)]
const CANVAS_TEXT: Ink = ([0x0000_00ff, 0xffff_ffff], 0);
#[cfg(not(exact_no_scene_colours))]
const CANVAS_TEXT: Ink = ([0; 2], exact_scene::ColourRole::CanvasText as u32);

/// A light and dark pair, or a role, with `own` as the element's text colour.
fn resolve(colour: Colour, own: Ink) -> Ink {
    match colour {
        Colour::Pair(pair) => (pair, 0),
        Colour::Role(role) => ([0; 2], role.into()),
        Colour::Current => own,
    }
}

/// A row that changes nothing yet.
fn bare(node: u32) -> HoverFeedback {
    HoverFeedback {
        node,
        opacity: 1.,
        scale_x: 1.,
        scale_y: 1.,
        ..Default::default()
    }
}

/// What a control shows with the keyboard's focus and while it is pressed, for a host without the
/// scene's table of presses. A row without flags changes nothing, and none names its node, so nodes
/// can share equal facts.
#[cfg(not(exact_core_no_std))]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct HeldLooks {
    pub focus: HoverFeedback,
    pub press: HoverFeedback,
}

impl<const SELECT: u32> Sites<SELECT> {
    /// `opacity` is the one at rest.
    #[cfg(not(exact_core_no_std))]
    pub(crate) fn held_looks(
        &self,
        core: &exact_core::CoreSession,
        row: &TextNode,
        site: Site,
        paint: Option<&PaintInputs<'_>>,
        opacity: f32,
    ) -> Option<HeldLooks> {
        let looks = self.hovers.as_deref();
        let focus = looks
            .and_then(|l| l.focus.as_ref())
            .and_then(|l| self.look_row(l, core, row, site, 0, paint));
        // Even a factor of one can undo a hover or focus scale.
        let scaled = || {
            focus.is_some_and(|f| f.flags & flag::HAS_SCALE != 0)
                || looks
                    .and_then(|l| l.hover.as_ref())
                    .and_then(|l| l.of(site.declaration, core, row))
                    .is_some_and(|look| look.scale.is_some())
        };
        let press = paint.and_then(|paint| self.press_row(core, row, paint, opacity, scaled));
        (focus.is_some() || press.is_some()).then(|| HeldLooks {
            focus: focus.unwrap_or_default(),
            press: press.unwrap_or_default(),
        })
    }

    #[cfg(not(exact_core_no_std))]
    fn press_row(
        &self,
        core: &exact_core::CoreSession,
        row: &TextNode,
        paint: &PaintInputs<'_>,
        opacity: f32,
        scaled: impl FnOnce() -> bool,
    ) -> Option<HoverFeedback> {
        use exact_core_plan::paint::{press_opacity_active, press_scale_active};
        let mut out = bare(0);
        let share = paint
            .press_opacity
            .filter(|v| press_opacity_active(*v))
            .map(|share| share * opacity);
        if let Some(to) = paint.press_opacity_to.or(share).filter(|v| v.is_finite()) {
            out.flags |= flag::HAS_OPACITY;
            out.opacity = to.clamp(0., 1.);
        }
        if let Some(scale) = paint.press_scale.filter(|v| {
            press_scale_active(*v) || v.is_finite() && (paint.press_owner.is_some() || scaled())
        }) {
            // Contract stores a factor on the pressed element and a target on a named child.
            let [x, y] = paint
                .scale
                .filter(|_| paint.press_owner.is_none())
                .unwrap_or([1.; 2]);
            out.flags |= flag::HAS_SCALE;
            (out.scale_x, out.scale_y) = (x * scale, y * scale);
        }
        if let Some([light, dark]) = paint.press_background_color {
            out.flags |= flag::HAS_BG;
            (out.bg_light, out.bg_dark) = (light, dark);
            out.roles = paint.press_background_role.into();
        }
        if out.flags == 0 {
            return None;
        }
        if let Some(owner) = paint.press_owner {
            out.up = self.around(core, row).position(|site| site == owner)? as u32;
        }
        Some(out)
    }

    /// The declarations of the box and of those around it, from the inside out.
    fn around<'a>(
        &'a self,
        core: &'a exact_core::CoreSession,
        row: &TextNode,
    ) -> impl Iterator<Item = u32> + 'a {
        let above = |&id: &SlotId| core.layout_output(id)?.parent;
        let boxes = core::iter::successors(Some(row.id), above);
        boxes.map(|id| self.site(core, id).map_or(u32::MAX, |(_, s)| s.declaration))
    }

    pub(super) fn look_row(
        &self,
        looks: &Looks,
        core: &exact_core::CoreSession,
        row: &TextNode,
        site: Site,
        node: u32,
        paint: Option<&PaintInputs<'_>>,
    ) -> Option<HoverFeedback> {
        let sites = || self.around(core, row);
        let distance = |owner| sites().position(|site| site == owner).map(|up| up as u32);
        let look = looks
            .of(site.declaration, core, row)
            .and_then(|look| Some((look, distance(look.owner)?)));
        let ink = looks
            .ink(&self.plan, core, row, sites())
            .and_then(|(look, ink)| Some((distance(look.owner)?, ink)));
        if look.is_none() && ink.is_none() {
            return None;
        }
        let mut out = bare(node);
        if let Some((up, ink)) = ink {
            (out.flags, out.ink_up) = (flag::HAS_INK, up);
            let ([light, dark], role) = resolve(ink, CANVAS_TEXT);
            (out.ink_light, out.ink_dark) = (light, dark);
            out.roles |= role << 8;
            // A border without a colour of its own is drawn in the text's.
            for side in 0..4 {
                if paint.is_none_or(|p| p.borders[side].is_none() && p.roles[side + 1] == 0) {
                    out.flags |= 1 << (flag::INK_SIDE_SHIFT + side as u32);
                }
            }
        }
        let Some((look, up)) = look else {
            return Some(out);
        };
        out.up = up;
        if let Some(opacity) = look.opacity {
            out.flags |= flag::HAS_OPACITY;
            out.opacity = opacity;
        }
        if let Some([x, y]) = look.scale {
            out.flags |= flag::HAS_SCALE;
            (out.scale_x, out.scale_y) = (x, y);
        }
        let own = row.layout.filter(|l| l.text.colour());
        let own = own.map_or(CANVAS_TEXT, |l| {
            let role = if l.text.role_ink() { l.color } else { 0 };
            (l.text.ink(l.color, l.dark), role)
        });
        if let Some(background) = look.background {
            let ([light, dark], role) = resolve(background, own);
            out.flags |= flag::HAS_BG;
            (out.bg_light, out.bg_dark) = (light, dark);
            out.roles |= role;
        }
        let sides = [
            (&mut out.top_light, &mut out.top_dark),
            (&mut out.right_light, &mut out.right_dark),
            (&mut out.bottom_light, &mut out.bottom_dark),
            (&mut out.left_light, &mut out.left_dark),
        ];
        for (side, (colour, (light, dark))) in look.borders.into_iter().zip(sides).enumerate() {
            let Some(colour) = colour else {
                continue;
            };
            let follows = flag::INK_SIDE_SHIFT + side as u32;
            out.flags &= !(1 << follows);
            if colour == Colour::Current && ink.is_some() {
                out.flags |= 1 << follows;
                continue;
            }
            let ([l, d], role) = resolve(colour, own);
            (*light, *dark) = (l, d);
            out.flags |= 1 << (flag::HAS_SIDE_SHIFT + side as u32);
            out.border_roles |= role << (8 * side);
        }
        Some(out)
    }
}

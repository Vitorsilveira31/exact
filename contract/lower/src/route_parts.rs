//! How a route enters and leaves: `::view-transition-new` and `::view-transition-old` on the
//! element with its `navigationKey` (LLP 1013 D1, D2). The text of each `animation` stands under a
//! reserved key of the route's dataset.

use crate::{err, LowerError, Lowerer};
use contract_syntax::{Attr, Expr};
use exact_motion::{Animations, Property};

/// The declaration of how a route comes in.
pub const NEW: &str = "::view-transition-new animation";
/// The declaration of how a route goes away.
pub const OLD: &str = "::view-transition-old animation";

/// The part that `name` declares a property of.
fn part(name: &str) -> Option<&str> {
    let (part, _) = name.split_once(' ')?;
    matches!(part, "::view-transition-new" | "::view-transition-old").then_some(part)
}

/// Whether `name` is a declaration in either part.
pub(crate) fn declares(name: &str) -> bool {
    part(name).is_some()
}

/// What to write in place of a declaration that the parts do not take.
pub(crate) fn hint(name: &str) -> Option<String> {
    let part = part(name)?;
    Some(format!(
        "; `{part}` takes `animation` alone, as in `animation=\"fade-in 180ms ease-out both\"`"
    ))
}

impl Lowerer<'_> {
    /// Check the parts among the `attrs` of a `tag`.
    pub(crate) fn check_route_parts(
        &mut self,
        is_route: bool,
        tag: &str,
        attrs: &[Attr],
    ) -> Result<(), LowerError> {
        let word = |name: &str| {
            let value = attrs.iter().rfind(|a| a.name == name).map(|a| &a.value);
            match value {
                Some(Expr::Str(text, _)) => text.as_str(),
                _ => "",
            }
        };
        for a in attrs {
            let Some(part) = part(&a.name) else {
                continue;
            };
            if crate::dataset::part_key(&a.name).is_none() {
                let hint = hint(&a.name).unwrap_or_default();
                let message = format!("`{tag}` has no attribute `{}`{hint}", a.name);
                return err("lower-unknown-attr", message, a.span);
            }
            if !is_route {
                let message = format!("`{part}` says how a route enters or leaves, and this `{tag}` is not a route. Put it on the element with the route's `navigationKey`. For an element that moves between two pages, use `sharedElement`.");
                return err("lower-attr-tag", message, a.span);
            }
            let presentation = word("navigationPresentation");
            if matches!(presentation, "modal" | "popover" | "inspector") {
                let message = format!("The system moves a route with `navigationPresentation=\"{presentation}\"`, so it takes no `{part}`. Remove the block, or push the route or present it `fullscreen`.");
                return err("lower-attr-tag", message, a.span);
            }
            if !word("navigationSource").is_empty() {
                let message = format!("A route with `navigationSource` grows out of that element, so it takes no `{part}`. Keep one of the two.");
                return err("lower-attr-tag", message, a.span);
            }
            self.check_page_animation(part, a)?;
            if let Some(sites) = &mut self.sites {
                sites.page_motion.get_or_insert(a.span);
            }
        }
        Ok(())
    }

    /// Each value is a literal animation that ends and moves the page as one picture. `none` has one
    /// spelling, because the script of a web page compares it as text.
    fn check_page_animation(&self, part: &str, attr: &Attr) -> Result<(), LowerError> {
        let refused = |span, message| err("lower-attr-value", message, span);
        let Some(values) = crate::shorthands::literals(&attr.value) else {
            let message = format!("`animation` in `{part}` takes a literal or a choice between literals, as in `(calm ? \"none\" : \"fade-in 180ms ease-out both\")`.");
            return refused(attr.span, message);
        };
        for (text, span) in values {
            let list = match Animations::parse(text) {
                Ok(list) if !list.0.is_empty() || text == "none" => list,
                _ => {
                    let message = format!("`{text}` is not an `animation`. In `{part}`, name `keyframes` and a duration, as in `fade-in 180ms ease-out both`, or write `none` to change the page at once.");
                    return refused(span, message);
                }
            };
            for a in &list.0 {
                let name = &a.name;
                let Some(properties) = self.keyframes.get(name) else {
                    let message =
                        format!("`{part}` names `{name}`, and no `keyframes {name}` is declared");
                    return err("lower-animation-name", message, span);
                };
                let moves = |p: &&Property| {
                    !matches!(
                        p,
                        Property::Opacity
                            | Property::Translate
                            | Property::Scale
                            | Property::Rotate
                    )
                };
                let other = match self.transform_motion.lists(name) {
                    true => Some("transform"),
                    false => properties.iter().find(moves).map(|p| p.name()),
                };
                if let Some(property) = other {
                    let message = format!("`keyframes {name}` sets `{property}`, and `{part}` moves the whole page as one picture. Its keyframes take `opacity`, `translate`, `scale` and `rotate`.");
                    return refused(span, message);
                }
            }
            if list
                .0
                .iter()
                .any(|a| a.paused || a.iterations.is_infinite())
            {
                let message = format!("The `animation` in `{part}` must end, because the page change lasts until it does. Remove `infinite` or `paused`.");
                return refused(span, message);
            }
        }
        Ok(())
    }
}

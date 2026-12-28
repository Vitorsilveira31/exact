//! The canvases that an app's own `Surface` draws (LLP 1009): what the host mounts and passes on,
//! and what a surface sends back.
use crate::Session;
use exact_core_plan::{scheme_colour, surface_colour_value, SurfaceColour};
use exact_scene::NativeEvent;

/// The role that a design or a canvas names.
#[cfg(exact_dynamic_colours)]
fn role(name: &str) -> Option<exact_scene::ColourRole> {
    let name = name.strip_prefix("-exact-").unwrap_or(name);
    let mut roles = (0..=u8::MAX).map_while(exact_schema::metrics::role_of);
    let index = roles.position(|role| role.name.eq_ignore_ascii_case(name))?;
    exact_scene::ColourRole::of(index as u32 + 1)
}

impl Session {
    /// The mounted canvases that name a surface, when they or an argument changed since the last
    /// call. For each there is its node, its generation, and the length and the bytes of its name
    /// and of its arguments, then the axes the page can scroll. Every number is a little-endian `u32`.
    pub fn take_shown_surfaces(&mut self) -> Option<Vec<u8>> {
        let mut rows = Vec::new();
        let colour = |node, text: &str| self.surface_colour(node, text);
        for (node, generation, name, args) in self.engine.shown_surfaces_with(colour) {
            rows.extend(node.to_le_bytes());
            rows.extend(generation.to_le_bytes());
            for field in [name.as_bytes(), &args] {
                rows.extend((field.len() as u32).to_le_bytes());
                rows.extend(field);
            }
            rows.extend(
                self.engine
                    .surface_pans(node, generation)
                    .unwrap_or(0)
                    .to_le_bytes(),
            );
        }
        if self.shown_surfaces == rows {
            return None;
        }
        self.shown_surfaces.clone_from(&rows);
        Some(rows)
    }

    /// A colour that a canvas passes. A canvas that the host's scene does not have yet has no place.
    fn surface_colour(&self, node: u32, text: &str) -> Option<[u8; 4]> {
        self.snapshot.item(node)?;
        let rgba = self.colour_at(self.engine.plan(), node, text);
        Some(rgba.unwrap_or_default())
    }

    /// `AccentColor` is the nearest `accent-color`. That and every other role is else the design's
    /// colour for it, and else the system's.
    pub(crate) fn colour_at(
        &self,
        plan: &exact_plan::Plan,
        node: u32,
        text: &str,
    ) -> Option<[u8; 4]> {
        let dark = crate::material::effective_dark(&self.snapshot, node, self.dark, false);
        let SurfaceColour { value, own } = surface_colour_value(plan, text)?;
        #[cfg(exact_dynamic_colours)]
        use crate::dynamic_colours::{argb_to_rgba, effective_accent_argb, resolve_ink};
        #[cfg(exact_dynamic_colours)]
        if value.eq_ignore_ascii_case("AccentColor") {
            if let Some(accent) = effective_accent_argb(&self.snapshot, node, dark) {
                return Some(argb_to_rgba(accent).to_be_bytes());
            }
        }
        let fixed = scheme_colour(own.unwrap_or(value), dark);
        #[cfg(exact_dynamic_colours)]
        let fixed = fixed.or_else(|| {
            let palette = self.dynamic_colours.palette.as_ref();
            let role = own.and_then(role).or_else(|| role(value))?;
            resolve_ink(&self.snapshot, node, role, dark, self.dark, palette).map(argb_to_rgba)
        });
        fixed.map(u32::to_be_bytes)
    }

    /// Gives the page a surface's message, or the reason that it failed. It answers false, and
    /// does nothing, while the scene that the host took last does not have the canvas.
    pub fn surface_event(
        &mut self,
        node: u32,
        generation: u32,
        failed: bool,
        text: String,
        now_ms: u64,
    ) -> bool {
        let item = self.snapshot.item(node);
        if item.is_none_or(|item| item.node.generation != generation) {
            return false;
        }
        let kind = match failed {
            true => NativeEvent::ImageError,
            false => NativeEvent::Message,
        };
        let revision = self.snapshot.header.revision;
        self.native_event(revision, node, generation, kind as u32, text, now_ms);
        true
    }
}

#[cfg(all(test, exact_android_canvas))]
mod tests {
    use crate::{FixedMeasure, SafeAreaInsets, Session, Viewport};

    /// The node, the generation, the name and the arguments of the one canvas.
    fn canvas(rows: &[u8]) -> (u32, u32, &[u8], &[u8]) {
        let word = |at: usize| u32::from_le_bytes(rows[at..at + 4].try_into().unwrap());
        let args = 12 + word(8) as usize;
        let end = args + 4 + word(args) as usize;
        assert_eq!(rows.len(), end + 4);
        assert_eq!(word(end), 2);
        (word(0), word(4), &rows[12..args], &rows[args + 4..end])
    }

    #[test]
    fn a_page_tells_its_canvases_once_and_hears_the_ones_that_the_host_shows() {
        let source = r#"component App:
  state level = 1
  state shown = true
  action hear(text: string):
    level = 2
  action fail(why: string):
    shown = false
  view:
    column:
      if shown:
        canvas surface=meter(level=level) touch-action="pan-down" message=hear error=fail width=20 height=20
      text "Meter"
"#;
        let plan = contract::compile(source).unwrap().encode();
        let viewport = Viewport {
            width: 390.,
            height: 844.,
            font: 16.,
        };
        let mut session =
            Session::boot(&plan, 1, viewport, SafeAreaInsets::default(), FixedMeasure).unwrap();
        let rows = session.take_shown_surfaces().unwrap();
        let (node, generation, name, args) = canvas(&rows);
        assert_eq!(name, b"meter");
        assert!(args.ends_with(&1f64.to_le_bytes()));
        assert_eq!(session.take_shown_surfaces(), None);

        session.take_and_acknowledge_delta().unwrap();
        assert!(!session.surface_event(node, generation + 1, false, "old".into(), 10));
        assert_eq!(session.take_shown_surfaces(), None);
        assert!(session.surface_event(node, generation, false, "tap".into(), 20));
        let rows = session.take_shown_surfaces().unwrap();
        assert_eq!(canvas(&rows).0, node);
        assert!(canvas(&rows).3.ends_with(&2f64.to_le_bytes()));

        assert!(session.surface_event(node, generation, true, "lost".into(), 30));
        assert_eq!(session.take_shown_surfaces(), Some(vec![]));
        session.take_and_acknowledge_delta().unwrap();
        assert!(!session.surface_event(node, generation, false, "late".into(), 40));
    }
}

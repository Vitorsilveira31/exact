use super::*;

// An AppKit safe rectangle can reach past the view. Only the part
// inside its bounds is unavailable to layout. Leave invalid data invalid.
pub(super) fn clearance(raw: SafeAreaInsets) -> SafeAreaInsets {
    insets(inset_edges(raw).map(|v| if v.is_finite() { v.max(0.) } else { v }))
}

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32> InsetViewport
    for CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    fn resize_with_window_insets(
        &mut self,
        viewport: Viewport,
        insets: SafeAreaInsets,
        mut window: exact_engine_api::WindowInsets,
    ) -> Verdict {
        let mut next = self.viewport_sample();
        next.width = viewport.width;
        next.height = viewport.height;
        next.font = viewport.font;
        next.safe_area = if cfg!(exact_host_appkit) || window.frames.is_some() {
            clearance(insets)
        } else {
            insets
        };
        if let Some(dark) = window.system_dark {
            next.preferences = (next.preferences & !16) | (u32::from(dark) << 4);
        }
        if let Some(on) = window.screen_reader {
            next.preferences = (next.preferences & !(3 << 17)) | (1 << 17) | (u32::from(on) << 18);
        }
        if let Some(on) = window.fullscreen {
            // The display-mode bits: `fullscreen` is 2, and 0 is the host's usual mode.
            next.preferences = (next.preferences & !(7 << 11)) | (u32::from(on) << 12);
        }
        if let Some(bits) = window.display {
            let mask = exact_engine_api::WindowInsets::DISPLAY;
            next.preferences = (next.preferences & !mask) | (bits & mask);
        }
        let gap = self.window.layout_env().keyboard_gap;
        // Keep the host values for hierarchy readers. Only layout uses page points.
        let frames = window.frames.take();
        let bands;
        let native = if let Some(frames) = &frames {
            let zoom = frames.page_zoom;
            if !zoom.is_finite() || zoom <= 0. {
                return Verdict::AppRefused;
            }
            bands = appkit_bands(frames, insets, window.content, window.screen);
            let native = NativeReport {
                auxiliary: (window.screen.is_some() && frames.reads_auxiliary)
                    .then_some(&frames.auxiliary),
                ..NativeReport::chain(&bands)
            };
            if !native.valid_appkit() {
                return Verdict::AppRefused;
            }
            if zoom != 1. {
                let logical =
                    |edges| super::insets(inset_edges(edges).map(|v| (f64::from(v) / zoom) as f32));
                next.safe_area = logical(next.safe_area);
                window.content = window.content.map(logical);
                window.screen = window.screen.map(logical);
            }
            Some(native)
        } else {
            None
        };
        self.resize_placed_at::<true>(next, gap, Some(window), native, false)
    }

    fn resize_with_insets(&mut self, viewport: Viewport, insets: SafeAreaInsets) -> Verdict {
        #[cfg(exact_host_appkit)]
        let insets = clearance(insets);
        // An exactViewport resource can read the edges without any linked inset style.
        if self.window.env.is_some() || self.window.points.is_some() {
            let mut next = self.viewport_sample();
            next.width = viewport.width;
            next.height = viewport.height;
            next.font = viewport.font;
            next.safe_area = insets;
            let gap = self.window.layout_env().keyboard_gap;
            return self.resize_placed_at::<true>(next, gap, None, None, false);
        }
        self.log.resize_refused = None;
        let Some(values) = LayoutEnv::edges_units(inset_edges(insets)) else {
            return Verdict::AppRefused;
        };
        self.resize_viewport::<true>(viewport, Some(values))
    }
}

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    /// Give `env(-exact-display-corner-radius)` its value, in points. `None` leaves the name
    /// undefined, so that a fallback applies. Only the boxes that read it are published again.
    pub fn set_display_corner(&mut self, radius: Option<f32>) -> Verdict {
        let mut env = self.window.layout_env();
        if env.display_corner == radius {
            return Verdict::Idle;
        }
        env.display_corner = radius;
        if env.validate().is_err() {
            return Verdict::AppRefused;
        }
        self.drain();
        let styles = self.admitted.links().styles;
        let linked = styles.is_some_and(|style| style.insets.is_some());
        if let Some(session) = self.session.as_mut().filter(|_| linked) {
            let resized = session.resize_env_sample(
                &self.view.sites.roots,
                self.window.viewport,
                self.window.body,
                Sample {
                    preferences: self.window.preferences(),
                    ..Sample::from_env(&env)
                },
                Some(env),
                None,
            );
            if let Err(error) = resized {
                return self.resize_error(error);
            }
            // A painted corner leaves no edit in the core, so require a publication without one.
            self.view.status.changed(true);
        }
        let font = self.window.font_points();
        let held = self.window.env.get_or_insert_with(|| {
            Box::new(state::BoxedEnv {
                chain: None,
                keyboard_reported: false,
                announced_keyboard: 0.,
                preferences: 0,
                env,
                font,
            })
        });
        held.env = env;
        Verdict::Accepted
    }
}

impl WindowState {
    pub(crate) fn geometry(
        &self,
    ) -> (
        exact_core::layout_seam::LayoutEnv,
        Option<exact_core_plan::NativeSnapshot>,
        bool,
    ) {
        (
            self.layout_env(),
            self.env.as_deref().and_then(|e| e.chain.clone()),
            self.env.as_deref().is_some_and(|e| e.keyboard_reported),
        )
    }
}

pub(super) fn band(relation: u32, rect: SegmentRect, insets: Option<SafeAreaInsets>) -> NativeBand {
    NativeBand {
        relation,
        available: u32::from(insets.is_some()),
        frame: [rect.x, rect.y, rect.width, rect.height],
        insets: inset_edges(insets.unwrap_or_default()),
        ..Default::default()
    }
}

fn appkit_bands(
    frames: &WindowFrames,
    insets: SafeAreaInsets,
    content: Option<SafeAreaInsets>,
    screen: Option<SafeAreaInsets>,
) -> [NativeBand; 6] {
    let session = Some(insets);
    // The content view supplies its own raw safe area, independent of contentLayoutRect.
    let root = Some(frames.content_safe);
    [
        band(0, frames.session, session),
        band(2, frames.session, session),
        band(3, frames.content, root),
        band(4, frames.content, root),
        band(6, frames.content, content),
        band(7, frames.display, screen),
    ]
}

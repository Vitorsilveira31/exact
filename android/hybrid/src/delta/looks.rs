//! What the canvas paints on a node while a control around it is held, or while a pointer is over
//! an element around it. The rows arrive ahead of the touch, so neither asks the session.
use super::*;

const HOVER: u8 = 0x29;

impl Session {
    /// The node `up` places above `id`, or 0 outside the scene.
    #[allow(dead_code)]
    fn above(&self, id: u32, up: u32) -> u32 {
        std::iter::successors(Some(id), |id| self.snapshot.parent(*id))
            .nth(up as usize)
            .unwrap_or(0)
    }

    /// The shadows of a box and its text, its border pattern and the blur of its picture.
    pub(super) fn encode_box_paint(
        &self,
        buf: &mut Vec<u8>,
        id: u32,
        shade: impl Fn(u32, u32) -> u32,
    ) {
        #[cfg(any(feature = "box-shadows", not(target_os = "android")))]
        if let Some((_, wire)) = self.snapshot.row::<exact_scene::BoxShadow>(id) {
            let layers = exact_scene::shadow::decode_base64_wire(wire).expect("scene shadow");
            for layer in layers.iter().filter(|layer| !layer.drop || layer.glyph) {
                let rgba = shade(layer.light_rgba, layer.dark_rgba);
                // The scene stores sigma for glyphs. Canvas layers share the CSS blur length.
                let (tag, blur) = if layer.glyph {
                    (0x82, 2.0 * layer.blur)
                } else {
                    (0x80 | u8::from(layer.inset), layer.blur)
                };
                buf.push(tag);
                push_floats(buf, [layer.offset_x, layer.offset_y, blur, layer.spread]);
                push_u32(buf, rgba_to_argb(rgba));
            }
        }
        #[cfg(any(feature = "border-patterns", not(target_os = "android")))]
        if let Some((border, _)) = self.snapshot.row::<exact_scene::BorderPattern>(id) {
            buf.push(0x21);
            push_u32(buf, border.styles);
        }
        #[cfg(any(feature = "image-blur", not(target_os = "android")))]
        if let Some((blur, _)) = self.snapshot.row::<exact_scene::ForegroundBlur>(id) {
            buf.push(0x22);
            push_floats(buf, [blur.radius]);
        }
        let _ = (buf, id, shade);
    }

    pub(super) fn encode_looks(&self, buf: &mut Vec<u8>, id: u32, dark: bool) {
        #[cfg(any(feature = "press", not(target_os = "android")))]
        self.encode_press(buf, id, dark);
        #[cfg(any(
            exact_hover_look,
            not(any(target_os = "android", exact_no_scene_colours))
        ))]
        self.encode_hover(buf, id, dark);
        let _ = (buf, id, dark);
    }

    #[cfg(any(feature = "press", not(target_os = "android")))]
    fn encode_press(&self, buf: &mut Vec<u8>, id: u32, dark: bool) {
        use exact_scene::motion::press_flag::UP_SHIFT;
        let Some((press, _)) = self.snapshot.row::<exact_scene::PressFeedback>(id) else {
            return;
        };
        let up = press.flags >> UP_SHIFT;
        let kind = if up == 0 { 0x10 } else { 0x30 };
        buf.push(kind | press.flags as u8 & 0x0f);
        if up > 0 {
            push_u32(buf, self.above(id, up));
        }
        push_floats(buf, [press.opacity, press.scale]);
        let background = if dark { press.bg_dark } else { press.bg_light };
        push_u32(buf, rgba_to_argb(background));
    }

    #[cfg(any(
        exact_hover_look,
        not(any(target_os = "android", exact_no_scene_colours))
    ))]
    fn encode_hover(&self, buf: &mut Vec<u8>, id: u32, dark: bool) {
        let Some((look, _)) = self.snapshot.row::<exact_scene::HoverFeedback>(id) else {
            return;
        };
        let colour = |light, night, role: u32| {
            #[cfg(exact_dynamic_colours)]
            if let Some(argb) = exact_scene::ColourRole::of(role & 0xff).and_then(|role| {
                let palette = self.dynamic_colours.palette.as_ref();
                dynamic_colours::resolve_look(&self.snapshot, id, role, dark, palette)
            }) {
                return argb;
            }
            let _ = role;
            rgba_to_argb(if dark { night } else { light })
        };
        buf.push(HOVER);
        push_u32(buf, look.flags);
        push_u32(buf, self.above(id, look.up));
        push_u32(buf, self.above(id, look.ink_up));
        push_floats(buf, [look.opacity, look.scale_x, look.scale_y]);
        let sides = look.border_roles;
        for argb in [
            colour(look.bg_light, look.bg_dark, look.roles),
            colour(look.top_light, look.top_dark, sides),
            colour(look.right_light, look.right_dark, sides >> 8),
            colour(look.bottom_light, look.bottom_dark, sides >> 16),
            colour(look.left_light, look.left_dark, sides >> 24),
            colour(look.ink_light, look.ink_dark, look.roles >> 8),
        ] {
            push_u32(buf, argb);
        }
    }
}

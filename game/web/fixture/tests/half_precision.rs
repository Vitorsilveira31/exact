//! What a page's schema example answers its build about half precision.
use exact_game_core::*;
use exact_game_render_core::{
    Changes, Pass, Pipeline, Producer, Records, Registrar, Reported, Role, ViewMath,
};
use exact_game_web::{Renderer, WebGame};

struct Text(&'static str);
impl Producer for Text {
    fn register(&mut self, r: &mut Registrar<'_>) {
        r.name("text");
        r.shader(self.0);
        r.pipeline(Pipeline::new(Role::DepthOnly, "text", &[]));
    }
    fn sync(&mut self, _: &Changes<'_>, _: &mut Records<'_>) {}
    fn draw(&self, _: Role, _: &mut Pass<'_>) {}
    fn report(&self, _: &ViewMath, _: &mut Reported<'_>) {}
}

struct Shaded<const HALF: bool>;
impl<const HALF: bool> Game for Shaded<HALF> {
    type Args = ();
    fn registration() -> Registration {
        Registration::new()
    }
    fn setup(_: &mut World, _: &()) {}
    fn tick(_: &mut World, _: &Input, _: &()) {}
}
impl<const HALF: bool> WebGame for Shaded<HALF> {
    fn producers(renderer: &mut Renderer) {
        renderer.add(Text(if HALF {
            "alias shading = f32;"
        } else {
            "// alias shading = f32;"
        }));
    }
    fn identity() -> Identity {
        Identity::default()
    }
}

#[test]
fn the_page_build_learns_whether_a_registered_shader_has_a_half_form() {
    use exact_game_web::schema::half_precision;
    assert!(half_precision::<Shaded<true>>());
    assert!(!half_precision::<Shaded<false>>());
}

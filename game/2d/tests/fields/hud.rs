use super::*;
use exact_game_core::*;
use exact_game_render_core::{Renderer, MAX_CLIPS};
use exact_gpu_device::Capabilities;
use std::{cell::RefCell, rc::Rc};

struct Inspect(Rc<RefCell<ScreenHud>>);

impl Producer for Inspect {
    fn register(&mut self, r: &mut Registrar<'_>) {
        self.0.borrow_mut().register(r);
    }

    fn sync(&mut self, changes: &Changes<'_>, out: &mut Records<'_>) {
        self.0.borrow_mut().sync(changes, out);
    }

    fn forget_view(&mut self, view: ViewId) {
        self.0.borrow_mut().forget_view(view);
    }

    fn draw(&self, role: Role, pass: &mut Pass<'_>) {
        self.0.borrow().draw(role, pass);
    }

    fn report(&self, view: &ViewMath, out: &mut Reported<'_>) {
        self.0.borrow().report(view, out);
    }
}

fn inspect(hud: ScreenHud) -> (Renderer, Rc<RefCell<ScreenHud>>) {
    let hud = Rc::new(RefCell::new(hud));
    let mut renderer = Renderer::for_post(Capabilities::default(), 1, 1);
    renderer.add(Inspect(hud.clone()));
    (renderer, hud)
}

#[test]
fn screen_hud_releases_the_pixel_allocation_at_registration() {
    let atlas = Atlas::new([64, 32], [4, 2], vec![123; 64 * 32 * 4]);
    let (_, hud) = inspect(Sprites::screen_hud().atlas(atlas));
    let atlas = &hud.borrow().atlas;
    assert_eq!(
        atlas.rgba.capacity(),
        0,
        "HUD retained a second pixel buffer"
    );
    assert_eq!(atlas.size(), [64, 32]);
    assert_eq!(atlas.cells(), 8);
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Data)]
enum Scene {
    Rects(u32),
    Clipped(u32),
    #[default]
    Blank,
}
components! { resources: [Scene] }

impl Game for Scene {
    type Args = Self;

    fn registration() -> Registration {
        Registration::new()
            .list(list())
            .list(super::list())
            .list(exact_game_render_core::list())
    }

    fn setup(w: &mut World, scene: &Scene) {
        w.insert_resource(*scene);
    }

    fn tick(_: &mut World, _: &Input, _: &Scene) {}
    fn present(_: &Read, _: &mut Present, _: &Settings) {}

    fn view(w: &Read, v: &mut ViewTick) {
        let scene = *w.resource::<Scene>();
        match scene {
            Scene::Rects(n) | Scene::Clipped(n) => {
                for i in 0..n {
                    let mut rect =
                        HudRect::new(Vec2::ZERO, Vec2::ONE, [w.tick().0 as u8, 0, 0, 255]);
                    if matches!(scene, Scene::Clipped(_)) {
                        rect = rect.clip([i as f32, 0., 1., 1.]);
                    }
                    v.instance(&[i]).look(rect);
                }
            }
            Scene::Blank => {
                let text = HudText::new("  \n ", Vec2::ZERO, 12., [255; 4]);
                v.instance("plain").look(text.clone());
                v.instance("clipped").look(text.clip([0., 0., 1., 1.]));
            }
        }
    }
}

fn setup(scene: Scene) -> (Sim, Renderer, Rc<RefCell<ScreenHud>>) {
    let sim = Sim::new::<Scene>(scene, 1, Identity::default()).unwrap();
    let (renderer, hud) = inspect(Sprites::screen_hud());
    (sim, renderer, hud)
}

fn view(id: u32) -> View {
    View::new(
        ViewId(id),
        Size {
            width: 64.,
            height: 64.,
        },
        1.,
    )
}

#[test]
fn removing_the_last_look_drops_the_view_map() {
    let (mut sim, mut renderer, hud) = setup(Scene::Clipped(1));
    let mut v = view(0);
    renderer.advance(&mut sim, &mut [&mut v], 1, &Settings::default());
    assert_eq!(hud.borrow().held.len(), 1);
    sim.edit(|w| *w.resource_mut::<Scene>() = Scene::Rects(0));
    renderer.advance(&mut sim, &mut [&mut v], 1, &Settings::default());
    assert!(hud.borrow().clips.is_empty());
    assert!(hud.borrow().held.is_empty());
}

#[test]
fn blank_text_needs_no_slot() {
    let (mut sim, mut renderer, hud) = setup(Scene::Blank);
    renderer.advance(&mut sim, &mut [&mut view(0)], 1, &Settings::default());
    assert!(hud.borrow().held.is_empty());
    assert!(hud.borrow().clips.is_empty());
}

#[test]
fn refusing_the_next_clip_keeps_only_drawn_slots() {
    let (mut sim, mut renderer, hud) = setup(Scene::Clipped(MAX_CLIPS as u32 + 1));
    let error = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| {
        renderer.advance(&mut sim, &mut [&mut view(0)], 1, &Settings::default());
    }))
    .unwrap_err();
    assert!(error
        .downcast_ref::<String>()
        .unwrap()
        .contains("exceeded the clip rectangle limit"));
    let hud = hud.borrow();
    assert_eq!(hud.clips.len(), MAX_CLIPS);
    assert_eq!(hud.held.get(&Some(ViewId(0))).unwrap().len(), MAX_CLIPS);
}

#[test]
fn forgetting_one_view_preserves_the_other_views_clipped_looks() {
    let (mut sim, mut renderer, hud) = setup(Scene::Clipped(2));
    renderer.advance(
        &mut sim,
        &mut [&mut view(0), &mut view(1)],
        1,
        &Settings::default(),
    );
    assert_eq!(hud.borrow().held.len(), 2);
    let peer = Some(ViewId(1));
    hud.borrow().held.get(&peer).unwrap().reset_comparisons();
    renderer.forget(ViewId(0));
    {
        let hud = hud.borrow();
        assert_eq!(hud.held.len(), 1);
        let kept = hud.held.get(&peer).unwrap();
        assert_eq!(kept.comparisons(), 0);
        assert_eq!(kept.len(), 2);
        assert!(kept.values().all(|s| s.parts == 1 && s.clip.is_some()));
        assert_eq!(hud.clips.len(), 2);
        assert!(hud.clips.iter().all(|c| c.2 == 1));
    }
    renderer.forget(ViewId(1));
    assert!(hud.borrow().clips.is_empty());
}

#[test]
#[allow(unexpected_cfgs)]
fn an_atlas_refuses_a_layer_or_picture_by_name() {
    let atlas = Atlas::flat(64, 1, &[[255; 4]]);
    let layer = crate::Sprite::in_layer(Filter::Nearest, 0, [0, 0, 64, 64], Vec2::ONE);
    let picture = crate::Sprite::of(crate::Picture(1));
    for (sprite, fix) in [
        (layer, "`Sprites::layers` for `Region::Layer`"),
        (
            picture,
            "`Sprites::pictures` for `Region::Picture` and for particle pictures",
        ),
    ] {
        let refused = std::panic::catch_unwind(|| atlas.region_rect(sprite.region)).unwrap_err();
        if cfg!(any(
            exact_delivery_refusals,
            exact_2d_delivery_refusals,
            all(target_arch = "wasm32", not(debug_assertions))
        )) {
            let data = refused
                .downcast::<crate::refusal::Refusal>()
                .expect("expected a coded refusal");
            assert_eq!(data.code, "E0852");
            assert!(data.arguments.is_empty());
        } else {
            let message = refused
                .downcast_ref::<&str>()
                .copied()
                .or_else(|| refused.downcast_ref::<String>().map(String::as_str))
                .unwrap_or_default();
            assert!(message.contains(fix), "{message}");
        }
    }
}

#[cfg(debug_assertions)]
#[test]
fn changed_rects_bound_slot_comparisons() {
    use exact_game_core::data::IndexFault;

    fn comparisons(n: u32, fault: IndexFault) -> u64 {
        let (mut sim, mut renderer, hud) = setup(Scene::Rects(n));
        let mut v = view(0);
        renderer.advance(&mut sim, &mut [&mut v], 1, &Settings::default());
        let scope = Some(ViewId(0));
        {
            let mut hud = hud.borrow_mut();
            let slots = hud.held.get_mut(&scope).unwrap();
            assert_eq!(slots.len(), n as usize);
            slots.set_fault(fault);
            slots.reset_comparisons();
        }
        renderer.advance(&mut sim, &mut [&mut v], 1, &Settings::default());
        let hud = hud.borrow();
        hud.held.get(&scope).unwrap().comparisons()
    }

    for fault in [IndexFault::None, IndexFault::Linear] {
        let small = comparisons(64, fault);
        let large = comparisons(512, fault);
        assert!(small >= 64 && large >= 512);
        // Eight times as many updates may double the search depth.
        assert_eq!(
            large <= 16 * small,
            fault == IndexFault::None,
            "{fault:?}: {small} to {large}"
        );
    }
}

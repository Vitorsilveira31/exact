//! The 3D stage of a script game: a world that holds the last scene its page sent,
//! drawn by the lit renderer. The script owns the rules; nothing here moves by itself.
#![forbid(unsafe_code)]

mod scene;
mod shapes;

use exact_game_3d::{
    effects_list, lamp_list, particles_list, AlphaMode, Emitter3D, Fog, Lamp, Lighting, Material,
    ParticleBlend, ParticleShape, Particles3D, ShadowQuality, Shadows, Shape, Solid, Solids,
    SurfacePattern,
};
use exact_game_core::math::{powf, Pose, Vec3};
use exact_game_core::*;
use exact_game_post::{
    ao_list, bloom_list, contact_shadows_list, AmbientOcclusion, Bloom, ContactShadows, LookPreset,
};
use exact_game_render_core::Adding;
use exact_game_web::{Capabilities, Renderer, WebGame};
pub use scene::{Air, Look, Prop, Shot, PUFF, TOPIC};
pub use shapes::shapes;

/// What a page starts the stage with.
#[derive(Clone, Copy, Debug, Default, PartialEq, Data)]
pub struct Args {
    pub paused: bool,
}

components! {
    saved: [Prop, Bulb],
    resources: [Shot],
}

/// A lamp of the scene.
#[derive(Clone, Copy, Debug, PartialEq, Data)]
pub struct Bulb {
    pub colour: [f32; 3],
    pub power: f32,
    pub reach: f32,
}

/// A light's rig, and the look its picture is finished with.
pub fn lighting(light: u8) -> (Lighting, fn(f32) -> LookPreset) {
    match light {
        1 => (Lighting::golden_hour(), LookPreset::golden_hour),
        2 => (Lighting::overcast(), LookPreset::daylight),
        3 => (Lighting::twilight(), LookPreset::twilight),
        4 => (Lighting::night(), LookPreset::night),
        _ => (Lighting::day(), LookPreset::daylight),
    }
}

/// The light of a scene, with what its game set of the air.
fn lit(shot: &Shot) -> Lighting {
    let (mut rig, _) = lighting(shot.light);
    let (air, unit) = (shot.air, powf(2.0, -rig.exposure));
    let bright = |colour: [f32; 3]| colour.map(|channel| channel * unit);
    if let Some(sky) = air.sky {
        rig.environment.zenith = bright(sky);
        rig.atmosphere.clouds = [0.0; 4];
    }
    if let Some(horizon) = air.horizon {
        rig.environment.horizon = bright(horizon);
        rig.atmosphere.dusk_strength = 0.0;
    }
    if let Some(ground) = air.ground {
        rig.environment.ground = bright(ground);
    }
    if let Some(sun) = air.sun {
        rig.sun.colour = sun;
    }
    if let Some([x, y, z]) = air.from {
        rig.sun.direction = Vec3::new(-x, -y, -z);
    }
    if let Some(far) = air.fog {
        rig.environment.fog = Fog::default();
        rig.atmosphere.linear_fog = [far * CLEAR, far, 1.0];
    }
    rig
}

/// The part of a game's fog, from the eye, in which nothing is lost.
const CLEAR: f32 = 0.3;
/// The finish that only gives off light.
const LIGHT: u8 = 13;

/// The light a white puff of smoke gives back: half the sun and the fill, and the sky.
pub fn haze(rig: &Lighting) -> [f32; 3] {
    let sky = &rig.environment;
    std::array::from_fn(|c| {
        let sun = rig.sun.colour[c] * rig.sun.illuminance;
        let fill = rig.fill.colour[c] * rig.fill.illuminance;
        (sun + fill) * 0.5 / core::f32::consts::PI
            + (sky.zenith[c] + sky.horizon[c]) * 0.5 * sky.ambient
    })
}

/// A puff: one particle that stands where its object does. It is lit as smoke is, or,
/// when it glows, adds its light to what is behind it.
fn puff(rig: &Lighting, prop: &Prop) -> Emitter3D {
    let [r, g, b, a] = prop.colour;
    let glows = prop.glow > 0.0;
    let light = if glows {
        [powf(2.0, -rig.exposure) * prop.glow; 3]
    } else {
        haze(rig)
    };
    let said = [
        linear(r) * light[0],
        linear(g) * light[1],
        linear(b) * light[2],
    ];
    let colour = [said[0], said[1], said[2], f32::from(a) / 255.0];
    Emitter3D::burst(1, 0, 0)
        .life(FOREVER, FOREVER)
        .velocity(Vec3::ZERO, 0.0)
        .accel(Vec3::ZERO)
        .drag(0.0)
        .colour(colour, colour)
        .size(prop.size, prop.size)
        .shape(ParticleShape::SoftDisc)
        .blend(if glows {
            ParticleBlend::Additive
        } else {
            ParticleBlend::Alpha
        })
        .world_space(false)
}

/// A solid: its finish, in the colour its game gave or the finish's own, which is also
/// the colour it glows in.
fn solid(prop: &Prop, light: u8, finishes: &[Material]) -> Solid {
    let [r, g, b, a] = prop.colour;
    let given = [linear(r), linear(g), linear(b)];
    let mut solid = Solid::new(shapes::id(prop.shape), shapes::material(prop.look));
    if a > 0 {
        let unlit = prop.look % SEEN_THROUGH == LIGHT;
        let [r, g, b] = if unlit { [0.0; 3] } else { given };
        solid = solid.base([r, g, b, f32::from(a) / 255.0]);
    }
    if prop.glow > 0.0 {
        let unit = powf(2.0, -lighting(light).0.exposure) * prop.glow;
        let [r, g, b, _] = finishes[usize::from(prop.look)].base;
        let colour = if a > 0 { given } else { [r, g, b] };
        solid = solid.emissive(colour.map(|channel| channel * unit));
    }
    solid
}

/// Seconds no session reaches, so a puff never ages.
const FOREVER: f32 = 1.0e8;

/// A colour's channel in linear light.
fn linear(channel: u8) -> f32 {
    powf(f32::from(channel) / 255.0, 2.2)
}

pub struct Stage;

impl Game for Stage {
    type Args = Args;

    fn registration() -> Registration {
        Registration::new()
            .hz(60)
            .pause("paused")
            .list(list())
            .list(exact_game_3d::list())
            .list(effects_list())
            .list(lamp_list())
            .list(particles_list())
            .list(exact_game_post::list())
            .list(exact_game_post::grade_list())
            .list(exact_game_post::tone_map_list())
            .list(ao_list())
            .list(contact_shadows_list())
            .list(bloom_list())
            .list(exact_game_render_core::list())
    }

    fn setup(world: &mut World, _: &Args) {
        world.insert_resource(Shot::default());
    }

    fn tick(world: &mut World, input: &Input, _: &Args) {
        for message in input.messages().iter().filter(|m| m.topic == TOPIC) {
            if let Ok(bytes) = message.value::<Vec<u8>>() {
                scene::apply(world, &bytes);
            }
        }
    }

    fn present(read: &Read, present: &mut Present, _: &Settings) {
        let finishes = finishes();
        present.global(|out| {
            lit(&out.resource::<Shot>(read)).present_with_atmosphere(out);
        });
        present.each::<Prop>(read, |_, prop, out| {
            if prop.shape == PUFF {
                let rig = lit(&out.resource::<Shot>(read));
                out.look(puff(&rig, prop));
                return;
            }
            let light = out.resource::<Shot>(read).light;
            out.look(solid(prop, light, &finishes));
        });
        present.each::<Bulb>(read, |_, bulb, out| {
            let unit = powf(2.0, -lighting(out.resource::<Shot>(read).light).0.exposure);
            out.look(Lamp::new(bulb.colour, unit * bulb.power, bulb.reach));
        });
    }

    fn view(read: &Read, view: &mut ViewTick) {
        let shot = read.resource::<Shot>();
        view.camera(Camera::new(
            Pose::looking_at(shot.eye, shot.target, shot.up),
            Lens::perspective(shot.fov, 0.05),
        ));
        let (rig, look) = (lit(&shot), lighting(shot.light).1);
        let sun = rig.sun.direction;
        look(rig.exposure)
            .contact_shadows(
                ContactShadows::sun([sun.x, sun.y, sun.z])
                    .max_distance(0.3)
                    .strength(0.4),
            )
            .apply(view);
    }
}

/// What a finish's number gains when its colour is see-through.
const SEEN_THROUGH: u8 = 17;

/// The finishes a scene names, in the order their numbers count, then each again for a
/// see-through colour.
pub fn finishes() -> Vec<Material> {
    use SurfacePattern::{
        Brick, Cobble, Grass, Pixels, Planks, Shingles, Stone, Stucco, Tiles, Water,
    };
    let patterned = |colour, roughness: f32, pattern, scale, strength| {
        Material::new(colour)
            .roughness(roughness)
            .pattern(pattern, scale, strength)
    };
    let mut all = vec![
        Material::new([0.8; 3]).roughness(0.78),
        Material::new([0.8; 3]).roughness(0.36).clearcoat(0.3),
        Material::new([0.8; 3]).roughness(0.14).clearcoat(0.9),
        Material::new([0.75; 3]).metallic(0.94).roughness(0.28),
        patterned([0.62, 0.58, 0.51], 0.84, Stone, 1.0, 0.72),
        patterned([0.52, 0.22, 0.16], 0.82, Brick, 1.0, 0.85),
        patterned([0.42, 0.26, 0.14], 0.80, Planks, 1.0, 0.80),
        patterned([0.62, 0.23, 0.13], 0.62, Shingles, 1.0, 0.85),
        patterned([0.86, 0.80, 0.70], 0.84, Stucco, 1.5, 0.75),
        patterned([0.66, 0.60, 0.52], 0.80, Cobble, 1.0, 0.55),
        patterned([0.16, 0.32, 0.11], 0.90, Grass, 2.0, 0.85),
        patterned([0.07, 0.32, 0.42], 0.08, Water, 1.0, 0.90).clearcoat(0.92),
        Material::new([0.22, 0.44, 0.14])
            .roughness(0.74)
            .sway(0.07)
            .translucency(0.6),
        Material::new([1.0, 0.92, 0.78]).roughness(0.3).casts(false),
        Material::new([0.7, 0.85, 0.95])
            .roughness(0.05)
            .alpha(AlphaMode::Blended)
            .casts(false),
        patterned([0.7; 3], 0.88, Pixels, 1.0, 1.0),
        patterned([0.7; 3], 0.45, Tiles, 1.0, 1.0),
    ];
    assert_eq!(all.len(), usize::from(SEEN_THROUGH));
    all.extend_from_within(..);
    for finish in &mut all[usize::from(SEEN_THROUGH)..] {
        *finish = finish.alpha(AlphaMode::Blended).casts(false);
    }
    all
}

/// The renderer's solids, with every shape and finish a scene names, then the game's
/// own shapes.
pub fn solids(own: Vec<Shape>) -> Solids {
    let mut solids = Solids::new();
    solids.shadows(
        Shadows::new()
            .distance(60.0)
            .size(1024)
            .quality(ShadowQuality::High)
            .filter_radius(1.6),
    );
    solids.effects();
    solids.translucency();
    solids.panes();
    solids.lamps();
    let stock = shapes().into_iter().map(|(_, shape)| shape);
    for (at, shape) in stock.chain(own).enumerate() {
        assert_eq!(solids.shape(shape), shapes::id(at as u8));
    }
    for (at, finish) in finishes().into_iter().enumerate() {
        assert_eq!(solids.material(finish), shapes::material(at as u8));
    }
    solids
}

impl WebGame for Stage {
    fn renderer(capabilities: Capabilities, generation: u32, lifetime: u64) -> Renderer {
        Renderer::for_post(capabilities, generation, lifetime)
    }

    fn producers(renderer: &mut Renderer) {
        renderer.add(Particles3D::new());
        renderer
            .add(exact_game_post::post!(lit; builtins, AmbientOcclusion, ContactShadows, Bloom));
        renderer.light(ViewId(0));
    }

    fn identity() -> Identity {
        Identity {
            logic: 0x7374_6167_6500_0001,
            content: 0,
        }
    }
}

/// Adds the solids, with the shapes a game's page sent.
pub fn prepare(adding: &mut Adding, bytes: Vec<u8>) -> Result<(), &'static str> {
    let own = shapes::read(&bytes).ok_or("a shape's bytes are cut short")?;
    adding.add(solids(own));
    Ok(())
}

/// Gives the world the scene in the session's bytes, for its next tick.
#[cfg(target_arch = "wasm32")]
pub fn send(session: &mut exact_game_web::Session) -> u32 {
    let payload = data::encode(&std::mem::take(&mut session.bytes));
    let Some(at) = session.shared().sim().map(Sim::tick) else {
        return 1;
    };
    let kind = InputKind::Message(Inbound {
        topic: TOPIC.into(),
        payload,
    });
    let player = Player(0);
    let done = session.shared().input(InputEvent { at, player, kind });
    session.done(done)
}

#[cfg(target_arch = "wasm32")]
exact_game_web::export!(Stage, presentation = prepare);

#[cfg(target_arch = "wasm32")]
exact_game_web::calls! {
    scene(s) -> u32 = send(s);
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_solid_glows_in_its_own_colour_or_its_finishs() {
        let finishes = finishes();
        let glowing = |colour| {
            let prop = Prop {
                set: 0,
                nth: 0,
                shape: 0,
                look: 3,
                colour,
                glow: 2.0,
                size: 0.0,
            };
            solid(&prop, 0, &finishes)
        };
        let metal = Solid::new(shapes::id(0), shapes::material(3));
        let unit = 2.0 * powf(2.0, -lighting(0).0.exposure);
        assert_eq!(glowing([0; 4]), metal.clone().emissive([0.75 * unit; 3]));
        let red = metal.base([1.0, 0.0, 0.0, 1.0]);
        assert_eq!(glowing([255, 0, 0, 255]), red.emissive([unit, 0.0, 0.0]));
    }
}

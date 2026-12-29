//! The bytes a page sends for each picture, and the world they become. An object
//! that did not change writes nothing, so the renderer keeps what it drew.

use crate::Bulb;
use exact_game_core::math::{Pose, Quat, Vec3};
use exact_game_core::*;

pub const TOPIC: &str = "scene";

/// One object: which shape and finish, its colour with alpha 0 for the finish's
/// own, and its glow. Its [`Transform`] says where it is.
#[derive(Clone, Copy, Debug, PartialEq, Data)]
pub struct Prop {
    /// The set it belongs to, 0 for the objects sent with every picture.
    pub set: u32,
    /// Its place in the set.
    pub nth: u32,
    pub shape: u8,
    pub look: Look,
    pub colour: [u8; 4],
    pub glow: f32,
    /// How wide a puff is; a solid's size is its [`Transform`]'s.
    pub size: f32,
}

pub type Look = u8;

/// The shape number of a soft round puff, which is no solid.
pub const PUFF: u8 = 255;

/// The camera and the light.
#[derive(Clone, Copy, Debug, PartialEq, Data)]
pub struct Shot {
    pub light: u8,
    pub eye: Vec3,
    pub target: Vec3,
    pub up: Vec3,
    pub fov: f32,
    pub air: Air,
}

/// What a game set of the light's air, each in linear light.
#[derive(Clone, Copy, Debug, Default, PartialEq, Data)]
pub struct Air {
    pub sky: Option<[f32; 3]>,
    pub horizon: Option<[f32; 3]>,
    pub ground: Option<[f32; 3]>,
    pub sun: Option<[f32; 3]>,
    /// The direction the sun is in.
    pub from: Option<[f32; 3]>,
    /// The metres at which things are lost in the fog.
    pub fog: Option<f32>,
}

impl Default for Shot {
    fn default() -> Self {
        Self {
            light: 0,
            eye: Vec3::new(0.0, 4.0, 10.0),
            target: Vec3::ZERO,
            up: Vec3::Y,
            fov: 1.0,
            air: Air::default(),
        }
    }
}

pub(crate) struct Bytes<'a>(pub &'a [u8]);

impl Bytes<'_> {
    pub fn take<const N: usize>(&mut self) -> Option<[u8; N]> {
        let (head, rest) = self.0.split_first_chunk::<N>()?;
        self.0 = rest;
        Some(*head)
    }
    pub fn u32(&mut self) -> Option<u32> {
        self.take().map(u32::from_le_bytes)
    }
    pub fn f32(&mut self) -> Option<f32> {
        self.take()
            .map(f32::from_le_bytes)
            .filter(|n| n.is_finite())
    }
    pub fn vec3(&mut self) -> Option<Vec3> {
        Some(Vec3::new(self.f32()?, self.f32()?, self.f32()?))
    }
}

/// A set count that says the set is gone.
const GONE: u32 = u32::MAX;

/// Reads a scene into the world. Bytes cut short leave what follows as it was.
pub(crate) fn apply(world: &mut World, bytes: &[u8]) {
    let _ = read(world, &mut Bytes(bytes));
}

/// Which are set, one bit each, then all of them.
fn air(bytes: &mut Bytes) -> Option<Air> {
    let set = bytes.u32()?;
    let mut nth = 0;
    let mut next = || {
        let way = bytes.vec3()?;
        nth += 1;
        Some((set & (1 << (nth - 1)) != 0).then_some([way.x, way.y, way.z]))
    };
    Some(Air {
        sky: next()?,
        horizon: next()?,
        ground: next()?,
        sun: next()?,
        from: next()?,
        fog: bytes.f32().map(|fog| (fog > 0.0).then_some(fog))?,
    })
}

fn read(world: &mut World, bytes: &mut Bytes) -> Option<()> {
    let light = bytes.u32()? as u8;
    let shot = Shot {
        light,
        eye: bytes.vec3()?,
        target: bytes.vec3()?,
        up: bytes.vec3()?,
        fov: bytes.f32()?,
        air: air(bytes)?,
    };
    if *world.resource::<Shot>() != shot {
        *world.resource_mut::<Shot>() = shot;
    }
    let mut lamps = Vec::new();
    for _ in 0..bytes.u32()? {
        let at = Pose {
            translation: bytes.vec3()?,
            ..Pose::IDENTITY
        };
        let bulb = Bulb {
            colour: [bytes.f32()?, bytes.f32()?, bytes.f32()?],
            power: bytes.f32()?,
            reach: bytes.f32()?,
        };
        lamps.push((bulb, Transform(at)));
    }
    replace(world, lamps, |_| true);
    while !bytes.0.is_empty() {
        let (set, count) = (bytes.u32()?, bytes.u32()?);
        let mut props = Vec::new();
        for nth in 0..if count == GONE { 0 } else { count } {
            let [shape, look, _, _] = bytes.take()?;
            let mut prop = Prop {
                set,
                nth,
                shape,
                look,
                colour: bytes.take()?,
                glow: bytes.f32()?,
                size: 0.0,
            };
            let at = Pose {
                translation: bytes.vec3()?,
                rotation: Quat {
                    x: bytes.f32()?,
                    y: bytes.f32()?,
                    z: bytes.f32()?,
                    w: bytes.f32()?,
                },
                scale: bytes.vec3()?,
            };
            if shape == PUFF {
                prop.size = at.scale.x;
            }
            props.push((prop, Transform(at)));
        }
        replace(world, props, |prop: &Prop| prop.set == set);
    }
    Some(())
}

/// Makes the entities that `mine` picks hold exactly `now`, in order.
fn replace<C: Writable + Copy + PartialEq>(
    world: &mut World,
    now: Vec<(C, Transform)>,
    mine: impl Fn(&C) -> bool,
) where
    (C, Transform): GameBundle,
{
    let had: Vec<(Entity, C, Transform)> = world
        .query::<(&C, &Transform)>()
        .iter()
        .filter(|(_, (value, _))| mine(value))
        .map(|(entity, (value, at))| (entity, *value, *at))
        .collect();
    for (nth, &(value, at)) in now.iter().enumerate() {
        let Some(&(entity, was, stood)) = had.get(nth) else {
            world.spawn((value, at));
            continue;
        };
        if was != value {
            *world.require_mut::<C>(entity) = value;
        }
        if stood != at {
            *world.require_mut::<Transform>(entity) = at;
        }
    }
    for (entity, _, _) in had.iter().skip(now.len()) {
        world.despawn(*entity);
    }
}

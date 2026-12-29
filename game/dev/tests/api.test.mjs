// `game api` answers from an engine's source (LLP 1183.001 A11): each case is a shape the
// engine's crates export items by.
import { afterAll, beforeAll, expect, test } from 'bun:test';
import { mkdirSync, mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { describe, indexOf, itemsOf, lookup } from '../api.mjs';

const FILES = {
  'game/GUIDE.md': '# Guide\n\n## 6. Cameras\n\nUse `exact_game_rigs`: `Follow::new(e).dead_zone(0.1)`.\n',
  'game/host/Cargo.toml': '[package]\nname = "exact-game-host"\n',
  'game/host/src/lib.rs': '//! A host.\npub struct Follow;\n',
  'game/rigs/Cargo.toml': '[package]\nname = "exact-game-rigs"\n',
  'game/rigs/src/lib.rs': `//! Camera rigs.
mod follow;
mod inner;
pub mod shapes;
pub use exact_game_sums as sums;
#[doc(hidden)]
pub use inner::Secret;
pub use follow::Follow;
`,
  'game/rigs/src/follow.rs': `/// Follows an entity.
#[derive(Clone)]
pub struct Follow {
    target: u32,
    /// How far it may stray.
    pub slack: f32,
}

impl Follow {
    /// A rig on \`target\`. It starts at rest.
    pub fn new(target: u32) -> Self {
        Self { target, slack: 0.0 }
    }
    /// Sets the dead zone.
    pub fn dead_zone(
        mut self,
        fraction: f32,
    ) -> Self {
        self
    }
    #[doc(hidden)]
    pub fn seeded(self) {}
    pub(crate) fn step(&mut self) {}
}

impl<T: Into<u32>> From<T> for Follow {
    pub fn odd() {}
}
`,
  'game/rigs/src/inner.rs': 'pub struct Secret;\npub struct Unexported;\nimpl Unexported {\n    pub fn reach(&self) {}\n}\n',
  'game/rigs/src/shapes.rs': 'pub trait Rig {\n    /// Moves it a tick.\n    fn step(&mut self) -> f32;\n}\n',
  'game/sums/Cargo.toml': '[package]\nname = "exact-game-sums"\n',
  'game/sums/src/lib.rs': `//! Sums.
macro_rules! record {
    ($name:ident { $($field:ident),+ }: $of:ty) => {
        pub struct $name {
            $(pub $field: $of),+
        }
    };
}
macro_rules! vector {
    ($name:ident { $($field:ident),+ }) => {
        impl $name {
            pub const fn new($($field: f32),+) -> Self {
                Self { $($field),+ }
            }
        }
    };
}
record! {
    /// A vector in the plane.
    Vec2 { x, y }: f32
}
vector!(Vec2 { x, y });
`,
};

let engine, crates;
beforeAll(() => {
  engine = mkdtempSync(join(tmpdir(), 'game-api-'));
  for (const [file, text] of Object.entries(FILES)) {
    mkdirSync(dirname(join(engine, file)), { recursive: true });
    writeFileSync(join(engine, file), text);
  }
  crates = indexOf(engine);
});
afterAll(() => rmSync(engine, { recursive: true, force: true }));

const paths = query => lookup(crates, query).map(item => item.path);

test('a type prints its path, its public fields and methods, and the guide on it, the taught crate first', () => {
  const text = describe(engine, 'Follow');
  expect(text).toStartWith(`exact_game_rigs::Follow  game/rigs/src/follow.rs:3
  /// Follows an entity.
  pub struct Follow {
      /// How far it may stray.
      pub slack: f32,
  }
  pub fn new(target: u32) -> Self  :11
    A rig on \`target\`.
  pub fn dead_zone(mut self, fraction: f32) -> Self  :15
    Sets the dead zone.
`);
  expect(text.indexOf('exact_game_rigs::Follow')).toBeLessThan(text.indexOf('exact_game_host::Follow'));
  expect(text).toEndWith('guide: game/GUIDE.md:5 (6. Cameras)');
});

test('a method, a trait\'s method and a macro\'s type are found by the paths a game names', () => {
  expect(paths('Follow::dead_zone')).toEqual(['exact_game_rigs::Follow::dead_zone']);
  expect(paths('rig::STEP')).toEqual(['exact_game_rigs::shapes::Rig::step']);
  expect(describe(engine, 'sums::Vec2')).toBe(`exact_game_sums::Vec2  game/sums/src/lib.rs:4
  also exact_game_rigs::sums::Vec2
  /// A vector in the plane.
  pub struct Vec2 { x, y }: f32
  pub const fn new(x: f32, y: f32) -> Self  :12`);
});

test('a miss is refused with the nearest names', () => {
  expect(() => describe(engine, 'folow')).toThrow('the engine has no public item "folow"; the nearest are Follow; fix: ./game api Follow');
  for (const asked of ['zone', 'deadZone', 'dead_z', 'ded_zone']) expect(() => describe(engine, asked)).toThrow('; fix: ./game api dead_zone');
  expect(() => describe(engine, 'start_zone')).toThrow('; fix: ./game api dead_zone');
  expect(() => describe(engine, 'quaternion')).toThrow('fix: ./game api, which lists the crates');
});

test('what a game cannot name is not answered', () => {
  for (const name of ['Secret', 'Unexported', 'reach', 'seeded']) expect(() => paths(name)).toThrow(`no public item "${name}"`);
});

/** Reading the text alone finds items a game cannot name, so the check above needs the exports. */
test('seeded: an index of every `pub` item answers with an unexported type', () => {
  const every = [{ items: itemsOf(FILES['game/rigs/src/inner.rs']).map(item => ({ ...item, path: item.name })) }];
  expect(lookup(every, 'Unexported')).toHaveLength(1);
});

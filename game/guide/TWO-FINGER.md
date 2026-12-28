<!-- Published on exact.expo.dev. Keep contributor notes, LLPs, and checklists in README.md or issues/. -->

# Two-finger and multi-touch input

A game world reads one pointer by default. A world can opt in to follow several
fingers in the same view, so a player can steer with one thumb and jump with
the other, or drag several pieces at once. On iOS, Android and the web a world can
receive every finger, up to sixteen.

## Two fingers on iOS

`worlds` in `app.json` maps each Contract canvas surface to its Rust world
crate. List the surface under `apple.twoFingerWorlds` as well. For a surface
named `arena`:

```json
{
  "worlds": {
    "arena": "my-game"
  },
  "apple": {
    "twoFingerWorlds": ["arena"]
  }
}
```

Each name in `apple.twoFingerWorlds` must be a key in `worlds`. Surfaces
outside both contact lists keep their single primary pointer.

`exact check` rejects duplicate entries. `exact check ios` and the iOS build
also reject undeclared surfaces and report `check.finding` at the first
undeclared name. Run `exact build ios --plan` to check the list without
signing the app.

## Every finger on iOS, Android and the web

For an iOS or Android app, list the surface under `multiTouchWorlds`:

```json
{
  "worlds": {
    "world": "my-game"
  },
  "multiTouchWorlds": ["world"]
}
```

`exact check` refuses this key on macOS, Linux and Windows. On iOS, list a surface
under either `multiTouchWorlds` or `apple.twoFingerWorlds`. A surface listed in
both fails the check.

For a web page, add `multiTouch: true` to its `page.mjs`. The key in `app.json`
has no effect on the web, and `exact check web` warns about it. Set
`touch-action: none` on the canvas, so that the browser does not take a drag to
scroll or zoom. Each finger, mouse or pen is one contact. A page that captures
the mouse for looking around cannot use `multiTouch`; map its fingers with the
[`touch` option](WEB.md) instead.

Keep a row for each contact and find it by its slot. This game lets each finger
drag its own piece. Its `chain` also reads the single pointer of a host without
multi-touch, so the same code runs everywhere:

```rust
let player = input.player(Player(0));
let single = player.pointers().map(|p| (ContactSlot::First, p));
for (slot, p) in player.contacts().chain(single) {
    match p.phase {
        PointerPhase::Down => grab(w, slot, p),
        PointerPhase::Move => drag(w, slot, p),
        PointerPhase::Up | PointerPhase::Cancel => release(w, slot, p),
    }
}
```

A finger keeps its slot until it lifts. The next finger takes the first free
slot, so do not read an order or a hand into the slot's name. The complete game
is [Dice](https://github.com/expo/exact/tree/main/game/fixtures/dice), five dice
that five fingers can hold and drag at once.

The preview (`./game dev`) delivers one pointer. Build the page to try several
fingers.

## Read the contacts in a tick

In the game's tick, `input.player(player).contacts()` yields this tick's
`(ContactSlot, &Pointer)` pairs in the order they arrived. With two fingers
`ContactSlot` is `First` or `Second`. With multi-touch it continues through
`Sixteenth`, and `slot.index()` counts from zero. Each `Pointer` has a `phase`
(`Down`, `Move`, `Up` or `Cancel`) and a `position` in sixty-fourths of a
point:

```rust
use exact_game_core::{ContactSlot, Input, Player, PointerPhase, World};

fn tick(w: &mut World, input: &Input, _: &()) {
    let mut controls = w.resource_mut::<Controls>();
    for (slot, p) in input.player(Player(0)).contacts() {
        let held = matches!(p.phase, PointerPhase::Down | PointerPhase::Move);
        if slot == ContactSlot::First {
            controls.steering = held;
            controls.position = p.position[0];
        } else if slot == ContactSlot::Second {
            controls.jump_held = held;
            controls.jumps += u32::from(p.phase == PointerPhase::Down);
        }
    }
}
```

To give each thumb a fixed control, choose the control from the position of the
`Down` and keep that choice until the same slot reports `Up` or `Cancel`. When
the app is hidden, interrupted, loses focus or saves, each held slot is
cancelled at the next tick. A surface that did not opt in reads its primary
pointer through `pointers()`, and `contacts()` yields nothing.

## Record and test without a device

For a two-finger recording or test, pass the same flag to Cargo that the iOS
builder uses for `apple.twoFingerWorlds`:

```sh
RUSTFLAGS=--cfg=exact_game_two_contacts cargo test
```

For a multi-touch recording or test, pass both flags. The iOS, Android and
web builders set them when you opt in to multi-touch.

```sh
RUSTFLAGS='--cfg=exact_game_two_contacts --cfg=exact_game_multi_touch' cargo test
```

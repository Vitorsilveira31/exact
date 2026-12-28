/** The page: five dice, each under its own finger. */
export default {
  name: 'dice',
  package: 'exact-game-dice',
  title: 'Dice',
  tier: 'simple',
  html: 'web/index.html',
  seed: 1,
  shaders: 'shapes in fixture.wasm; the atlas is one white texel',
  start: options => ({ paused: !!options.paused }),
  keys: {},
  multiTouch: true,
  // Names a delivery still holds until the engine's owners of them change. Each list only falls.
  namesHeld: {
    nightly: ['Args', 'Entity', 'Pose', 'Quat', 'Shape', 'Sprite', 'Vec3'],
    stable: ['Args', 'Entity', 'Pose', 'Quat', 'Shape', 'Sprite', 'Vec3', 'WorldPose'],
  },
};

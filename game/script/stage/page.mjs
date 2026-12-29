/** The 3D page every script game shares: it draws the scene a script describes. */
export default {
  name: 'stage', package: 'exact-game-stage', title: 'Stage', tier: 'capabilities',
  html: 'web/index.html',
  shaders: 'lit 3D solids with shadows, surface patterns, lamps, occlusion, bloom and a filmic tone map',
  start: options => ({ paused: !!options.paused }),
  keys: {},
  // game.show(bytes) runs one tick on a scene's bytes and draws it.
  messages: { show: { id: 'integer', value: 'any' } },
  seams: [
    ['./host.mjs', "barrier: () => request('barrier'),", "barrier: () => request('barrier'), show: value => request('show', { value }, [value.buffer]),"],
    ['./worker.mjs', "    case 'barrier': return;\n", "    case 'barrier': return;\n    case 'show': put(data.value); invoke('scene'); advance(1); await draw(1, false); return;\n"],
  ],
  presentation: 'web/shapes.mjs',
  // Names a delivery still holds until the engine's owners of them change.
  namesHeld: {
    nightly: ['Args', 'Atmosphere', 'Emitter3D', 'Entity', 'Environment', 'Fill', 'Lamp', 'Pose', 'Quat', 'Solid', 'Spot', 'Vec3'],
    stable: ['Args', 'Atmosphere', 'Emitter3D', 'Entity', 'Environment', 'Fill', 'Lamp', 'Pose', 'Quat', 'Solid', 'Spot', 'Vec3', 'WorldPose'],
  },
  allowances: { stable: { sort: 16_384, float: 18_787 } },
};

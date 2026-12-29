// The sticks and buttons fingers get, for the page that shows them and the picture that checks them.

const WAYS = ['left', 'right', 'up', 'down'], EDGE = 24, STICK = 120, BUTTON = 76;

/** What a window shows a game that reads the controls in `asked`: each stick and button by its middle and width, in the window's own pixels. */
export function facesOf(game, asked, width, height) {
  const faces = [], low = height - EDGE - STICK / 2, aims = asked.has('g.aim');
  if (['g.move', ...WAYS].some(name => asked.has(name))) faces.push({ name: 'g.move', label: '', x: EDGE + STICK / 2, y: low, size: STICK });
  if (aims) faces.push({ name: 'g.aim', label: '', x: width - EDGE - STICK / 2, y: low, size: STICK });
  const read = Object.keys(game.controls).filter(name => asked.has(name) && !WAYS.includes(name) && name !== 'start'), shown = new Map(Object.entries(game.touch ?? {})), keys = new Set();
  // Two names for one key are one button, under the game's own name for it.
  if (!game.touch) for (const name of read.sort((a, b) => game.named.includes(b) - game.named.includes(a))) {
    if (keys.has(game.controls[name][0])) continue;
    shown.set(name, name);
    for (const key of game.controls[name]) keys.add(key);
  }
  [...shown].forEach(([name, label], i) => {
    const across = i % 2, up = Math.floor(i / 2) * 88 + across * 34 + (aims ? STICK + 12 : 0);
    faces.push({ name, label, x: width - EDGE - BUTTON / 2 - across * 88, y: height - EDGE - BUTTON / 2 - up, size: BUTTON });
  });
  if (!game.named.includes('pause')) faces.push({ name: 'g.pause', label: 'II', x: width - 30, y: 30, size: 40 });
  if (asked.has('start') && !shown.has('start')) faces.push({ name: 'start', label: 'start', x: width / 2, y: height - EDGE - 26, size: 64 });
  return faces;
}

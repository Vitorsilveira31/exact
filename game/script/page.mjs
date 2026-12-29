// A script game in a page: the canvas, the clock, keys, touch, controllers, sound and saves.
import { Play, RATE } from './runtime.mjs';
import { Scene, shapesOf } from './scene.mjs';
import { speaker } from './sound.mjs';
import { facesOf } from './touch.mjs';

const PADS = ['pad:left', 'pad:right', 'pad:up', 'pad:down'];
const FACE = 'position:fixed;border-radius:50%;background:#0006;border:2px solid #fff9;color:#fff;font:600 15px system-ui;display:none;box-sizing:border-box;z-index:1;place-items:center;touch-action:none;user-select:none;-webkit-user-select:none';

/** Opens a checked game over the whole page. `stand` makes the 3D stage a game with a scene stands on. */
export function open(game, { seed = (Date.now() % 1e9) | 1, stand } = {}) {
  const sized = () => game.portrait && innerHeight > innerWidth ? game.portrait : game.size;
  let [width, height] = sized();
  const canvas = document.createElement('canvas'), ctx = canvas.getContext('2d');
  document.title = game.title ?? 'Game';
  document.body.style.cssText = 'margin:0;height:100dvh;overflow:hidden;background:#000;display:grid;place-items:center;touch-action:none';
  document.body.style.cursor = game.cursor ?? '';
  document.body.style.backgroundColor = game.background ?? '#000';
  canvas.style.cssText = 'position:relative;grid-area:1/1;touch-action:none;outline:none';
  canvas.tabIndex = 0;
  document.body.append(canvas);
  const layer = (w, h) => { const made = document.createElement('canvas'); made.width = w; made.height = h; return made; };
  const audio = speaker(), store = `exact:${game.title ?? location.pathname}`;
  let saved = {}, kept = '{}';
  try { kept = localStorage.getItem(store) ?? '{}'; saved = JSON.parse(kept); } catch { /* a page without storage plays unsaved */ }
  const play = new Play(game, { seed, saved, size: [width, height], layer, sound: audio.sound, hum: audio.hum, music: audio.music });

  // The 3D picture fills the window, behind the game's own box, and the two share a middle and a scale.
  let shown = -1, sent = 0, tall = 1;
  const ink = layer(1, 1).getContext('2d'), own = stand && shapesOf(game.shapes, ink), scene = stand && new Scene(own, ink);
  let stage;
  if (stand) {
    const behind = document.createElement('canvas');
    behind.style.cssText = 'position:fixed;inset:0;width:100vw;height:100dvh;outline:none';
    document.body.prepend(behind);
    stand(behind, own).then(made => { stage = made; }, error => fail(error));
  }

  // The game draws in its own pixels at any window size, so its transforms start from the page's scale.
  // Pixel art is drawn once at its own size, then enlarged by whole pixels and fitted to the window.
  let scale = 1;
  const art = game.pixelated && layer(width, height), pen = game.pixelated ? art.getContext('2d') : ctx;
  const set = ctx.setTransform.bind(ctx);
  if (!art) ctx.setTransform = (a, b, c, d, e, f) => {
    if (typeof a === 'object' || a === undefined) ({ a, b, c, d, e, f } = a ?? new DOMMatrix());
    set(a * scale, b * scale, c * scale, d * scale, e * scale, f * scale);
  };
  if (!art) ctx.resetTransform = () => set(scale, 0, 0, scale, 0, 0);
  const got = ctx.getTransform.bind(ctx);
  if (!art) ctx.getTransform = () => new DOMMatrix().scaleSelf(1 / scale).multiplySelf(got());
  const fit = () => {
    play.size = [width, height] = sized();
    if (art && (art.width !== width || art.height !== height)) { art.width = width; art.height = height; }
    const room = Math.min(innerWidth / width, innerHeight / height);
    scale = art ? Math.ceil(room * devicePixelRatio) : room * devicePixelRatio;
    canvas.width = Math.round(width * scale); canvas.height = Math.round(height * scale);
    canvas.style.width = `${width * room}px`; canvas.style.height = `${height * room}px`;
    tall = innerHeight / (height * room); shown = -1;
    ctx.resetTransform();
  };
  addEventListener('resize', fit); fit();

  const keys = new Set(), buttons = new Map(), known = new Set(Object.values(game.controls).flat());
  const sticks = { 'g.move': null, 'g.aim': null };
  let using = matchMedia('(pointer: coarse)').matches ? 'touch' : 'keys', pointer = null, turn = { x: 0, y: 0 };
  // A press shorter than a tick still reaches one.
  const brief = new Set();
  const free = code => !known.has(code) && !play.asked.has(code);
  addEventListener('keydown', event => {
    audio.open();
    // Control begins a shortcut of the browser's, unless the game has it as a key.
    if (event.metaKey || (event.ctrlKey && free('ControlLeft') && free('ControlRight'))) return;
    if (paused) { event.preventDefault(); return event.repeat ? undefined : pause(false); }
    if (free(event.code)) {
      if (event.code === 'KeyP' || event.code === 'Escape') return pause(true);
      if (event.code === 'KeyM') return audio.mute();
    }
    if (!free(event.code)) event.preventDefault();
    using = 'keys';
    if (!event.repeat) { keys.add(event.code); brief.add(event.code); }
  });
  addEventListener('keyup', event => keys.delete(event.code));
  addEventListener('blur', () => { keys.clear(); buttons.clear(); sticks['g.move'] = sticks['g.aim'] = null; if (pointer) pointer.down = false; });
  // P or Escape pauses and M mutes, unless the game reads that key itself.
  const veil = document.createElement('div');
  veil.textContent = 'Paused';
  veil.style.cssText = 'position:fixed;inset:0;display:none;place-items:center;background:#0009;color:#fff;font:600 32px system-ui;pointer-events:none;z-index:2';
  document.body.append(veil);
  let paused = false;
  function pause(on) {
    paused = on; veil.style.display = on ? 'grid' : 'none'; keys.clear(); brief.clear(); last = undefined;
    turn = { x: 0, y: 0 }; if (pointer) pointer.screen = undefined;
    if (on) audio.rest(); else audio.wake();
  }
  // A view turns with a locked mouse, or a finger dragged across the picture.
  const looks = game.mouse === 'look', turned = (x, y) => { turn = { x: turn.x + x, y: turn.y + y }; };
  addEventListener('contextmenu', event => event.preventDefault());
  addEventListener('wheel', event => { if (!paused) brief.add(event.deltaY < 0 ? 'wheel:up' : 'wheel:down'); }, { passive: true });
  const at = event => { const box = canvas.getBoundingClientRect(); return { x: (event.clientX - box.left) * width / box.width, y: (event.clientY - box.top) * height / box.height }; };
  let tapped = false, spent = 0;
  // A browser sends pointerdown for a mouse's first button and pointerup for its last. The others come with a move, so
  // every event tells which are down. Those in `spent` ended a pause, and count again once they were let go.
  const mouse = event => {
    if (event.pointerType === 'touch') return;
    spent &= event.buttons;
    for (const [bit, code] of [[1, 'mouse:0'], [4, 'mouse:1'], [2, 'mouse:2']]) {
      if (!(event.buttons & ~spent & bit)) keys.delete(code);
      else if (!keys.has(code)) { keys.add(code); brief.add(code); if (bit === 1) tapped = true; }
    }
  };
  document.addEventListener('pointerdown', event => {
    if (event.target !== canvas && event.target !== document.body && !stand) return;
    if (![canvas, document.body].includes(event.target) && event.target.tagName !== 'CANVAS') return;
    audio.open(); canvas.focus();
    if (looks && event.pointerType === 'mouse' && !document.pointerLockElement) canvas.requestPointerLock()?.catch?.(() => {});
    if (paused) { spent = event.buttons; return pause(false); }
    const touched = event.pointerType === 'touch';
    if (touched) { touch(); tapped = true; } else { using = 'keys'; mouse(event); }
    pointer = { ...at(event), down: touched || keys.has('mouse:0'), id: event.pointerId, screen: [event.clientX, event.clientY] };
    event.preventDefault();
  });
  document.addEventListener('pointermove', event => {
    // A finger on a stick or a button points at nothing.
    if (paused || [...faces.values()].includes(event.target)) return;
    mouse(event);
    const { screen, down: was = false, id } = pointer ?? {}, down = event.pointerType === 'touch' ? was : keys.has('mouse:0');
    if (document.pointerLockElement) { if (pointer) pointer.down = down; return turned(event.movementX, event.movementY); }
    if (was && id !== event.pointerId) return;
    if (looks && was && screen) turned(event.clientX - screen[0], event.clientY - screen[1]);
    pointer = { ...at(event), down, id: event.pointerId, screen: [event.clientX, event.clientY] };
  });
  // A browser gives the mouse back on Escape without a key press.
  document.addEventListener('pointerlockchange', () => { if (!document.pointerLockElement && !paused && free('Escape')) pause(true); });
  for (const name of ['pointerup', 'pointercancel']) document.addEventListener(name, event => {
    mouse(event);
    if (pointer?.id === event.pointerId) pointer.down = false;
  });

  // Fingers get sticks and buttons from the first touch on, where `facesOf` puts them.
  let touching = false, laid = '';
  const faces = new Map();
  function touch() { touching = true; using = 'touch'; }
  addEventListener('touchstart', touch, { passive: true });
  const faceOf = name => {
    const face = document.createElement('div'), press = body => face.addEventListener('pointerdown', event => { audio.open(); face.setPointerCapture(event.pointerId); body(event); });
    const release = body => { for (const kind of ['pointerup', 'pointercancel']) face.addEventListener(kind, body); };
    face.style.cssText = FACE; document.body.append(face);
    if (!(name in sticks)) {
      press(() => { if (name === 'g.pause') return pause(!paused); buttons.set(name, true); brief.add(game.controls[name][0]); face.style.background = '#fff6'; });
      release(() => { buttons.delete(name); face.style.background = '#0006'; });
      return face;
    }
    const knob = document.createElement('div');
    knob.style.cssText = 'width:52px;height:52px;border-radius:50%;background:#fff8;pointer-events:none';
    face.append(knob);
    const lean = event => {
      const box = face.getBoundingClientRect(), x = (event.clientX - box.left) / 60 - 1, y = (event.clientY - box.top) / 60 - 1, far = Math.max(1, Math.hypot(x, y));
      sticks[name] = Math.hypot(x, y) < 0.25 ? null : { x: x / far, y: y / far };
      knob.style.transform = `translate(${x / far * 34}px,${y / far * 34}px)`;
    };
    press(lean);
    face.addEventListener('pointermove', event => { if (face.hasPointerCapture(event.pointerId)) lean(event); });
    release(() => { sticks[name] = null; knob.style.transform = ''; });
    return face;
  };
  const layout = () => {
    const wanted = facesOf(game, play.fingers, innerWidth, innerHeight), now = JSON.stringify(wanted);
    if (now === laid) return;
    laid = now;
    for (const [name, face] of faces) if (!wanted.some(one => one.name === name)) { face.style.display = 'none'; buttons.delete(name); }
    for (const { name, label, x, y, size } of wanted) {
      if (!faces.has(name)) faces.set(name, faceOf(name));
      const face = faces.get(name);
      if (!(name in sticks)) face.textContent = label;
      Object.assign(face.style, { display: 'grid', left: `${x - size / 2}px`, top: `${y - size / 2}px`, width: `${size}px`, height: `${size}px` });
    }
  };

  const held = () => {
    const codes = new Set([...keys, ...brief]);
    let { 'g.move': lean, 'g.aim': aim } = sticks;
    for (const name of buttons.keys()) codes.add(game.controls[name][0]);
    for (const pad of navigator.getGamepads?.() ?? []) if (pad?.mapping === 'standard') {
      pad.buttons.forEach((button, i) => { if (button.pressed) codes.add(i >= 12 && i <= 15 ? PADS[[2, 3, 0, 1][i - 12]] : `pad:${i}`); });
      if (pad.buttons.some(button => button.pressed) || Math.hypot(...pad.axes) > 0.5) using = 'pad';
      if (Math.hypot(pad.axes[0], pad.axes[1]) > 0.25) lean = { x: pad.axes[0], y: pad.axes[1] };
      if (Math.hypot(pad.axes[2], pad.axes[3]) > 0.25) if (looks) turned(pad.axes[2] * 14, pad.axes[3] * 14); else aim = { x: pad.axes[2], y: pad.axes[3] };
    }
    if (lean) for (const [on, code] of [[lean.x < -0.4, 'pad:left'], [lean.x > 0.4, 'pad:right'], [lean.y < -0.4, 'pad:up'], [lean.y > 0.4, 'pad:down']]) if (on) codes.add(code);
    const look = turn;
    turn = { x: 0, y: 0 };
    return { codes, using, stick: lean, aim, look, pointer: pointer && { x: pointer.x, y: pointer.y, down: pointer.down || tapped } };
  };

  let last, owed = 0, failed = false;
  function fail(error) {
    if (failed) return;
    failed = true; audio.rest();
    const note = document.createElement('pre');
    note.textContent = `${error.message}\n\n${error.stack ?? ''}`;
    note.style.cssText = 'position:fixed;inset:auto 0 0 0;margin:0;padding:16px;background:#300d;color:#fcc;font:13px ui-monospace,monospace;white-space:pre-wrap;max-height:60dvh;overflow:auto';
    document.body.append(note); console.error(error);
  }
  let wrote = 0;
  const keep = () => {
    const text = JSON.stringify(play.saved);
    if (text === kept) return;
    kept = text;
    try { localStorage.setItem(store, text); } catch { /* unsaved */ }
  };
  const frame = now => {
    if (failed) return;
    requestAnimationFrame(frame);
    if (touching) layout();
    if (paused || (stand && !stage)) return;
    owed = Math.min(owed + (now - (last ?? now)) / 1000, 0.1); last = now;
    try {
      for (; owed >= 1 / RATE; owed -= 1 / RATE) { play.step(held()); brief.clear(); tapped = false; }
      // One picture may wait while another is drawn.
      if (stage && sent < 2 && shown !== play.tick) {
        sent += 1; shown = play.tick;
        stage.show(play.pose(scene), tall).then(() => { sent -= 1; }, fail);
      }
      if (stand) { set(1, 0, 0, 1, 0, 0); ctx.clearRect(0, 0, canvas.width, canvas.height); ctx.resetTransform(); if (art) pen.clearRect(0, 0, width, height); }
      play.draw(pen);
      if (art) { ctx.imageSmoothingEnabled = false; ctx.drawImage(art, 0, 0, canvas.width, canvas.height); }
    } catch (error) { return fail(error); }
    if (now - wrote > 500) { wrote = now; keep(); }
  };
  document.addEventListener('visibilitychange', () => { last = undefined; if (document.hidden) { keep(); audio.rest(); } else if (!paused) audio.wake(); });
  addEventListener('pagehide', keep);
  canvas.focus();
  requestAnimationFrame(frame);
  return play;
}

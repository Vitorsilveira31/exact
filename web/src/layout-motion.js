// Plays `-exact-layout-transition`. The browser lays the page out once, at the new boxes. Each
// marked box then moves from where it was shown, by a transform, and its content is never squeezed.
;(() => {
  const root = /*root*/null, timings = /*timings*/[], still = matchMedia('(prefers-reduced-motion: reduce)');
  const paint = ['background', 'borderTop', 'borderRight', 'borderBottom', 'borderLeft', 'borderRadius', 'boxShadow', 'outline',
    'outlineOffset', 'backdropFilter', 'filter', 'opacity', 'visibility', 'zIndex', 'translate', 'rotate', 'scale', 'transform', 'transformOrigin'];
  const clear = {backgroundColor: 'transparent', backgroundImage: 'none', borderColor: 'transparent', outlineColor: 'transparent', boxShadow: 'none', backdropFilter: 'none'};
  const pictures = 'img,video,canvas,svg', fields = 'input,textarea,select';
  // The laid-out box of each marked element: its place in its parent and its size.
  let boxes = new Map(), view, stamp;
  // The marked elements and their parents, whose sizes are observed.
  let watched = new Set();
  // What each moving element still has to cover, and the animations that show it.
  const moving = new Map();
  // The animations that keep a scroller from scrolling.
  let holds = [];

  // The box at the top of a fragment can have a shadow root as its parent.
  const parentOf = node => node.parentElement ?? root.host;

  function measure(node) {
    const css = getComputedStyle(node);
    if (!node.getClientRects().length || css.display === 'inline' && !node.matches(pictures) || node.matches(':modal,:popover-open')) return;
    let parent = parentOf(node);
    while (parent && getComputedStyle(parent).display === 'contents') parent = parent.parentElement;
    let place;
    if (node.offsetWidth === undefined) {
      // An SVG element has no offsets. Take what its own motion still adds out of the shown box.
      const shown = node.getBoundingClientRect(), from = parent.getBoundingClientRect(), left = remaining(node);
      // A rotated or scaled drawing already has its final size.
      if (!moving.get(node)?.scales) left[2] = left[3] = 0;
      place = [shown.left - from.left, shown.top - from.top, shown.width, shown.height].map((v, i) => Math.round(v - left[i]));
    } else {
      const from = css.position === 'fixed' || node.offsetParent === parent ? null : parent;
      place = [node.offsetLeft - (from?.offsetLeft ?? 0), node.offsetTop - (from?.offsetTop ?? 0), node.offsetWidth, node.offsetHeight];
    }
    // Scrolling moves a sticky box in its parent.
    if (css.position === 'sticky') place[0] = place[1] = 0;
    // A box that becomes fixed is placed from another origin. A list can reuse an element for another row.
    return {place, owner: (css.position === 'fixed')/*windows{*/ + (node.closest('[data-k^="w:"]')?.dataset.k ?? '')/*}else{*//*}windows*/};
  }

  // `play` tells a change of state from an image that loads or a window that changes size. `again`
  // starts the running motions anew over a layout that can have changed. `land` puts each box that
  // moved at its place, and the others move on.
  function check(play, again = play/*still{*/, land/*}else{*//*}still*/) {
    const size = innerWidth + ' ' + innerHeight, next = new Map(), seen = new Set(), starts = [];
    /*ends{*/const changed = play, landed = new Map();
    /*}else{*//*}ends*/if (size !== view || still.matches || document.hidden) {
      play = false;
      for (const node of moving.keys()) /*ends{*/{
        landed.set(node, moving.get(node).end);
        moving.get(node).end = null;
        /*}else{*//*}ends*/stop(node);/*ends{*/
      }/*}else{*//*}ends*/
    }
    view = size;
    stamp = performance.now();
    for (const node of root.querySelectorAll('[data-exact-move]')) {
      const now = measure(node), before = boxes.get(node), timing = timings[node.dataset.exactMove || -1];
      // A hidden element is observed too, because a window that changes size can show it.
      for (const box of [node, parentOf(node)]) if (!seen.has(box)) {
        seen.add(box);
        if (!watched.delete(box)) sizes.observe(box);
      }
      if (!now) continue;
      next.set(node, now);
      const same = before?.owner === now.owner, change = same ? before.place.map((v, i) => v - now.place[i]) : [0, 0, 0, 0];
      const moved = change.some(v => v);
      again ||= moved;
      if (!same || !timing/*still{*/ || land && moved/*}else{*//*}still*/) stop(node);
      // A moving box keeps its motion toward a place that shifts for another reason.
      else if (moved && play || moving.has(node)) starts.push([node, moved && play && change, timing]);
    }
    for (const box of watched) sizes.unobserve(box);
    watched = seen;
    for (const node of boxes.keys()) if (!next.has(node)) stop(node);
    /*ends{*/// A box that lands where it was going has ended its motion, unless this change moved it.
    for (const [node, end] of landed) end?.(!changed || next.get(node)?.place.every((v, i) => v === boxes.get(node)?.place[i]) === true);
    /*}else{*//*}ends*/boxes = next;
    if (again) {
      for (const start of starts) aim(...start);
      release();
      // Read every place before the first animation writes one.
      const ready = starts.filter(([node]) => moving.has(node)).map(([node]) => [node, prepare(node)]), fits = fitting();
      for (const [node, parts] of ready) show(node, parts);
      holds = fits.map(([port, axis]) => port.animate({[axis]: 'hidden'}, {fill: 'forwards'}));
    }
    changes.takeRecords();
  }

  const shown = motion => motion.parts[0]?.currentTime ?? motion.time;
  // An animation that every frame replaces never leaves its pending state, so its time is counted
  // here. The document's timeline stands still while no frame is drawn.
  const now = motion => motion.parts[0]?.pending && motion.parts[0].playState === 'running'
    ? motion.time + stamp - motion.since : shown(motion);
  const rest = (move, time) => {
    move.clock.currentTime = move.age + time;
    return 1 - move.clock.effect.getComputedTiming().progress;
  };
  const sum = (motion, time) => [0, 1, 2, 3].map(i => motion.moves.reduce((all, move) => all + move.change[i] * rest(move, time), 0));
  const remaining = node => moving.has(node) ? sum(moving.get(node), shown(moving.get(node))) : [0, 0, 0, 0];

  // Starts from what is on screen. Springs add up: each earlier one runs on, so the speed carries over.
  function aim(node, change, [duration, delay, easing, spring]) {
    const motion = moving.get(node), time = motion && now(motion);
    if (motion) hide(motion);
    if (!change) {
      motion.time = time;
      return;
    }
    /*ends{*/motion?.end?.(false);
    /*}else{*//*}ends*/let moves = [];
    if (motion && spring && motion.moves.every(move => move.spring)) {
      moves = motion.moves.filter(move => (move.age += time) < move.end);
    } else if (motion) change = sum(motion, time).map((v, i) => v + change[i]);
    const clock = new Animation(new KeyframeEffect(null, null, {duration, delay, easing, fill: 'both'}));
    if (duration + delay > 0 && (moves.length || change.some(v => Math.abs(v) >= .01))) {
      moves.push({change, clock, spring, age: 0, end: duration + delay});
      moving.set(node, {moves, time: 0, parts: []});
    /*ends{*/  // `motion-end.js` waits for this promise, which says whether the box arrived.
      node._move = new Promise(end => moving.get(node).end = end);
    /*}else{*//*}ends*/} else moving.delete(node);
  }

  // The keyframes of `pose`, sampled only where one easing cannot describe the motion.
  function track(motion, pose) {
    const [first, ...others] = motion.moves, end = pose([0, 0, 0, 0]);
    if (!others.length && !first.age) return [[pose(first.change), end], first.clock.effect.getTiming()];
    const duration = Math.max(...motion.moves.map(move => move.end - move.age)), steps = Math.ceil(duration * .12);
    motion.samples ??= Array.from({length: steps}, (_, i) => sum(motion, duration * i / steps));
    return [[...motion.samples.map(pose), end], {duration}];
  }

  // A box on its way can reach past the end of its scroller. An axis that needs no scrolling at the
  // new layout offers none until every box has arrived. A fragment or an embedded view leaves the
  // page around it alone.
  function fitting() {
    const end = /*page{*/null/*}else{*/root.host ?? root/*}page*/, fits = [];
    for (const [axis, side] of [['overflowX', 'Width'], ['overflowY', 'Height']]) {
      const seen = new Set();
      for (const node of moving.keys()) for (let port = parentOf(node); port && port !== end && !seen.has(port); port = parentOf(port)) {
        seen.add(port);
        const flow = getComputedStyle(port)[axis];
        if ((flow === 'auto' || flow === 'visible' && port === document.documentElement) && port['scroll' + side] <= port['client' + side]) fits.push([port, axis]);
        if (flow !== 'visible') break;
      }
    }
    return fits;
  }
  function release() {
    for (const hold of holds) hold.cancel();
    holds = [];
  }

  // The size belongs to a plate behind the element. The plate wears the element's paint, so its
  // corners, border and shadow keep their form while only this empty box changes size.
  function prepare(node) {
    const css = getComputedStyle(node), motion = moving.get(node), resizes = motion.moves.some(({change}) => change[2] || change[3]);
    const [, , width, height] = boxes.get(node).place, free = ['transform', 'rotate', 'scale'].every(name => css[name] === 'none');
    const parts = {css: {}, free, added: css.translate !== 'none', width, height, resizes, picture: node.matches(pictures)};
    for (const name of [...paint, 'overflowX', 'overflowY', 'display', 'minWidth', 'minHeight', 'clipPath']) parts.css[name] = css[name];
    parts.borders = ['Top', 'Right', 'Bottom', 'Left'].map(side => parseFloat(css[`border${side}Width`]) || 0);
    parts.radii = ['TopLeft', 'TopRight', 'BottomRight', 'BottomLeft'].map(corner => css[`border${corner}Radius`].split(' ')[0]);
    const bare = ['backgroundImage', 'boxShadow', 'backdropFilter', 'outlineStyle'].every(name => css[name] === 'none') && !parts.borders.some(v => v);
    const painted = !bare || css.backgroundColor !== 'rgba(0, 0, 0, 0)';
    // One color in a square box looks the same scaled, so that plate is never laid out again.
    parts.flat = bare && free && css.filter === 'none' && parts.radii.every(r => r === '0px') && width && height;
    // A virtualized list finds a row as the first child of its slot.
    if (!resizes || !painted || parts.picture/*windows{*/ || parentOf(node).dataset.k?.startsWith('w:')/*}else{*//*}windows*/) return parts;
    const box = node.getBoundingClientRect(), plate = motion.plate = document.createElement('div');
    plate.inert = true;
    plate.style.cssText = `position:${css.position === 'fixed' ? 'fixed' : 'absolute'};box-sizing:border-box;contain:strict;margin:0;pointer-events:none;left:${node.offsetLeft}px;top:${node.offsetTop}px;width:${width}px;height:${height}px`;
    parts.fit = [box.left, box.top];
    // A scroll-driven animation has no time to copy. The plate wears the values it has now.
    parts.running = node.getAnimations().filter(({timeline}) => timeline === document.timeline)
      .map(source => [source.effect.getKeyframes(), source.effect.getTiming(), source]);
    return parts;
  }

  function show(node, {css, free, added, width, height, resizes, picture, borders, radii, fit, running, flat}) {
    const motion = moving.get(node), {plate} = motion, px = (...values) => values.map(v => v + 'px').join(' ');
    const scales = motion.scales = picture && resizes && free && width && height, [ox, oy] = css.transformOrigin.split(' ').map(parseFloat);
    const place = ([x, y, w, h], scaled) => {
      if (!free) return {translate: px(x, y)};
      const sx = Math.max(0, 1 + w / width), sy = Math.max(0, 1 + h / height);
      return {transform: scaled ? `translate(${px(x - ox * (1 - sx))},${px(y - oy * (1 - sy))}) scale(${sx},${sy})` : `translate(${px(x)},${px(y)})`};
    };
    const clipped = [css.overflowX, css.overflowY], clips = resizes && !picture && css.clipPath === 'none' &&
      (clipped.some(v => v !== 'visible') || node.matches(fields));
    const [top, right, bottom, left] = borders;
    const inner = radii.map((r, i) => `calc(${r} - ${Math.max(borders[i < 2 ? 0 : 2], borders[i % 3 ? 1 : 3])}px)`).join(' ');
    const animate = (target, pose, options) => {
      const [frames, timing] = track(motion, pose), animation = target.animate(frames, {...timing, fill: 'backwards', ...options});
      animation.currentTime = motion.time;
      /*ends{*/animation.id = 'exact-move';
      /*}else{*//*}ends*/motion.parts.push(animation);
    };
    const composite = !free && added ? 'add' : 'replace';
    motion.since = stamp;
    animate(node, pose => place(pose, scales), {composite});
    motion.parts[0].onfinish = () => {
      /*ends{*/motion.end?.(true);
      /*}else{*//*}ends*/stop(node);
      changes.takeRecords();
    };
    if (clips) animate(node, ([, , w, h]) => ({clipPath: `inset(${px(top, right - w, bottom - h, left)} round ${inner})`}));
    // A closing box shows its content up to the moving edge, which the clip above follows.
    if (clips && motion.moves.some(({change}) => change[2] > 0 || change[3] > 0) && /flex|grid/.test(css.display) &&
        clipped.every(v => v === 'hidden' || v === 'clip') && !node.scrollLeft && !node.scrollTop) {
      const least = v => v === 'auto' ? '0px' : v;
      animate(node, () => ({overflow: 'visible', minWidth: least(css.minWidth), minHeight: least(css.minHeight)}));
    }
    if (!plate) return;
    for (const name of paint) plate.style[name] = css[name];
    if (css.translate !== 'none') plate.style.translate = css.translate.split(' ').map((v, i) => v.endsWith('%') ? px(parseFloat(v) * [width, height][i] / 100) : v).join(' ');
    node.before(plate);
    // Offsets are whole pixels.
    const at = plate.getBoundingClientRect(), off = [fit[0] - at.left, fit[1] - at.top];
    if (off.every(v => Math.abs(v) < 1)) {
      plate.style.left = px(node.offsetLeft + off[0]);
      plate.style.top = px(node.offsetTop + off[1]);
    }
    for (const [frames, timing, source] of running) {
      const animation = plate.animate(frames, timing);
      if (source.playState === 'paused') animation.pause();
      if (source.startTime === null) animation.currentTime = source.currentTime;
      else animation.startTime = source.startTime;
      motion.parts.push(animation);
    }
    animate(plate, pose => place(pose, flat), {composite});
    if (!flat) animate(plate, ([, , w, h]) => ({width: px(Math.max(0, width + w)), height: px(Math.max(0, height + h))}));
    animate(node, () => clear);
  }

  function hide(motion) {
    for (const part of motion.parts) {
      // An end that the browser has yet to report would stop the motion that follows.
      part.onfinish = null;
      part.cancel();
    }
    motion.parts = [];
    motion.plate?.remove();
    motion.plate = null;
  }
  function stop(node) {
    const motion = moving.get(node);
    moving.delete(node);
    if (motion) hide(motion);
    /*ends{*/motion?.end?.(false);
    /*}else{*//*}ends*/if (!moving.size) release();
  }

  const changes = new MutationObserver(() => check(true)), sizes = new ResizeObserver(() => check(false)), options = {capture: true};
  const start = () => {
    check(false);
    changes.observe(root, {subtree: true, childList: true, characterData: true, attributes: true});
    // A field that fits its content grows before the app hears of it.
    root.addEventListener('input', () => queueMicrotask(() => check(true)), options);
    root.addEventListener('load', () => check(false, true), options);
    /*still{*/
    root.addEventListener('exact-still', ({detail}) => {
      if (changes.takeRecords().length) check(true, true, detail);
    }, options);
    /*}else{*//*}still*/
    still.addEventListener('change', () => check(false), options);
  };
  /*embed{*/
  options.signal = routeEmbedAc.signal;
  options.signal.addEventListener('abort', () => {
    changes.disconnect();
    sizes.disconnect();
    for (const node of moving.keys()) stop(node);
  });
  // The first boxes are those of the address that the view opens at.
  queueMicrotask(() => options.signal.aborted || start());
  /*}else{*/
  if (document.readyState === 'loading') addEventListener('DOMContentLoaded', start, {once: true});
  else start();
  /*}embed*/
})();

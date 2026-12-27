export function property(item, key, value) {
  const { el } = item;
  if (key === 'sharedElement') el.dataset.sharedElement = value;
  else if (key === 'portal') item.portal = value;
  else if (key === '-exact-layout-transition') el.dataset.layoutTransition = value;
  else if (key === 'view-transition-new') el.dataset.enter = value;
  else if (key === 'view-transition-old') el.dataset.leave = value;
  else if (key === 'navigationSource') el.setAttribute(key, value);
  else return false;
  return true;
}

// Sample the authored spring into CSS linear() for the View Transition group.
function spring(spec) {
  const match = /^-exact-spring\(([\d.]+),\s*([\d.]+),\s*([\d.]+)\)$/.exec(spec);
  if (!match) return '';
  const [, stiffness, damping, mass] = match.map(Number);
  const decay = damping / (2 * mass);
  const w = Math.sqrt(stiffness / mass - decay ** 2);
  if (!(w > 0 && decay > 0)) return '';
  const duration = Math.log(1000) / decay;
  const values = Array.from({ length: 33 }, (_, n) => {
    const t = n / 32 * duration;
    return (1 - Math.exp(-decay * t) * (Math.cos(w * t) + decay / w * Math.sin(w * t))).toFixed(4);
  });
  return 'animation-duration:' + duration + 's;animation-timing-function:linear(' + values + ')';
}

function move(parent, el) {
  if (parent === el.parentNode) return;
  if (parent.moveBefore && el.isConnected && parent.isConnected) parent.moveBefore(el, null);
  else parent.append(el);
}

export function shared(ex, read, items) {
  const holder = document.createElement('div');
  holder.inert = true;
  holder.style.display = 'none';
  holder.dataset.exactPortals = '';
  document.body.append(holder);
  // The old parent may leave the DOM before the new one is attached. Keep
  // the portal connected through the commit, including its media element.
  function park() {
    items.forEach((item, i) => {
      if (!item.portal || !item.el.isConnected) return;
      const el = item.el;
      const target = items.findIndex(x => x?.el.id === item.portal);
      if (target < 0 || !ex.ex_visible(target) || !ex.ex_visible(i)) move(holder, el);
    });
  }
  function settle() {
    items.forEach((item, i) => {
      if (item.portal && ex.ex_visible(i)) move(document.getElementById(item.portal) || holder, item.el);
    });
    while (read(ex.ex_effect_kind()) === 'scrollIntoView') {
      const { id, key, block } = JSON.parse(read(ex.ex_effect_args()));
      ex.ex_effect_pop();
      const i = items.findIndex(x => x?.el.id === id);
      if (i < 0 || !items[i].records) continue;
      for (let row = 0; row < ex.ex_list_count(i); ++row) {
        if (read(ex.ex_list_key(i, row)) === key) {
          items[i].records.reveal(row, block);
          break;
        }
      }
    }
  }

  const style = document.createElement('style');
  document.head.append(style);
  const reduced = matchMedia('(prefers-reduced-motion: reduce)');
  const names = () => new Map(Array.from(document.querySelectorAll('[data-shared-element]'),
    el => [el.dataset.sharedElement, el]));
  let running, named = [];
  function mark(el, name) {
    el.style.viewTransitionName = name;
    named.push(el);
  }
  function clear() {
    for (const el of named) el.style.viewTransitionName = '';
    named = [];
    style.textContent = '';
    running = null;
  }
  function transition(render) {
    if (running) {
      running.skipTransition();
      clear();
    }
    const old = names();
    const route = items.find((item, i) => item?.el.isConnected && item.el.dataset.leave && !ex.ex_visible(i));
    const entering = items.find((item, i) => item && !item.el.isConnected && ex.ex_visible(i) &&
      Array.from({ length: ex.ex_style_count(i) }, (_, j) => read(ex.ex_style_key(i, j))).includes('view-transition-new'));
    const animate = !reduced.matches && document.startViewTransition && (old.size || route || entering);
    let index = 0;
    const handles = new Map();
    if (animate) {
      style.textContent = ':root{view-transition-name:none}';
      for (const [key, el] of old) {
        const name = 'exact-pair-' + ++index;
        handles.set(key, name);
        mark(el, name);
      }
      if (route) mark(route.el, 'exact-page');
    }
    function update() {
      for (const el of named) el.style.viewTransitionName = '';
      render();
      const rules = [];
      for (const [key, el] of names()) {
        const previous = old.get(key);
        if (!previous || previous === el) continue;
        el.scrollIntoView({ block: 'nearest', inline: 'nearest', behavior: 'instant' });
        if (!animate) continue;
        const name = handles.get(key);
        mark(el, name);
        const group = spring(el.dataset.layoutTransition || previous.dataset.layoutTransition);
        if (group) rules.push('::view-transition-group(' + name + '){' + group + '}');
      }
      if (!animate) return;
      if (entering) mark(entering.el, 'exact-page');
      const animation = entering?.el.dataset.enter || route?.el.dataset.leave;
      if (animation && animation !== 'none' && /^[\w. -]+$/.test(animation)) {
        rules.push('::view-transition-' + (entering ? 'new' : 'old') +
          '(exact-page){animation:' + animation + '}');
      }
      if (!rules.length) running?.skipTransition();
      else style.textContent += rules.join('');
    }
    if (!animate) return update();
    const active = running = document.startViewTransition(update);
    active.ready.catch(() => {});
    active.finished.finally(() => { if (running === active) clear(); });
  }
  return { park, settle, transition };
}

// Pay-for-use HTML media (<video> and <audio>) playback and transition controller.
// Emitted only by publications whose plan contains a Video/Audio node; 0 B otherwise.
const mediaStates = new WeakMap();
const mediaMounted = new Set();
const mediaErrorCodes = [null, 'aborted', 'network', 'decode', 'src-not-supported'];
let mediaHidden = false, mediaVisibilityHooked = false;

function mediaErrorCode(el) {
  return mediaErrorCodes[el?.error?.code] || 'error';
}

function mediaInactive(el) {
  if (mediaHidden || !el.isConnected || el.hidden) return true;
  let cur = el;
  while (cur && cur !== document) {
    if (cur.inert || cur.hidden || cur.getAttribute?.('data-route-top') === 'false') return true;
    cur = cur.parentElement;
  }
  return false;
}

function mediaEmitError(el, code) {
  const fn = el._mediaError;
  if (typeof fn === 'function') fn({ target: el, mediaError: code, stopPropagation() {} });
}

function mediaState(el) {
  let st = mediaStates.get(el);
  if (!st) {
    st = { props: {}, applied: {}, threshold: null, visibilityBlocked: false };
    st.onMeta = () => {
      if (st.retired || st.seek === undefined) return;
      const target = st.seek;
      st.seek = undefined;
      if (el.currentTime !== target) {
        try { el.currentTime = target; } catch { mediaEmitError(el, 'invalid-value'); }
      }
    };
    el.addEventListener('loadedmetadata', st.onMeta);
    /*past{*/
    // An element in the page's HTML can load or start before this script listens. It then sends what it is past once, in order.
    // An action can change the source, so each event looks again. The browser's own event can still follow its repeat. It isn't newer, so it stops here.
    const past = () => {
      const ready = el.readyState, runs = !el.paused;
      const all = { durationchange: ready, loadedmetadata: ready, canplay: ready > 2, play: runs, playing: ready > 2 && runs, ended: el.ended, error: el.error };
      return Object.keys(all).filter(type => all[type]);
    };
    const first = past(), heard = {};
    for (const type of first) el.addEventListener(type, event => event.timeStamp <= heard[type] ? event.stopImmediatePropagation() : heard[type] = event.isTrusted ? 0 : event.timeStamp, true);
    setTimeout(() => first.forEach(type => type in heard || past().includes(type) && el.dispatchEvent(new Event(type))));
    /*}else{*//*}past*/
    mediaStates.set(el, st);
    mediaMounted.add(el);
    if (!mediaVisibilityHooked && typeof document === 'object') {
      mediaVisibilityHooked = true;
      document.addEventListener('visibilitychange', () => {
        mediaHidden = document.visibilityState === 'hidden';
        mediaSyncAll();
      });
    }
  }
  return st;
}

function mediaPlay(el, st) {
  el.play()?.catch(err => {
    if (!st.retired && !st.paused && err?.name === 'NotAllowedError') mediaEmitError(el, 'not-allowed');
  });
}

function mediaSyncPlayback(el, st) {
  if (st.retired) return;
  const props = st.props;
  if (mediaInactive(el)) {
    if (!el.paused) {
      el.pause();
      st.inactivePaused = true;
    }
    if (props.paused !== undefined) st.paused = true;
    return;
  }
  const resumes = st.inactivePaused && el.hasAttribute('autoplay');
  st.inactivePaused = false;
  if (props.paused === undefined) {
    st.paused = undefined;
    if (resumes) mediaPlay(el, st);
    return;
  }
  const paused = !!props.paused || st.visibilityBlocked;
  if (paused !== st.paused || props.src !== st.applied.src) {
    st.paused = paused;
    if (paused) el.pause();
    else mediaPlay(el, st);
  }
}

function mediaSyncVisibility(el, st) {
  const props = st.props;
  const raw = props.playbackVisibilityThreshold;
  const num = raw == null ? NaN : Number(raw);
  const threshold = props.paused !== undefined && Number.isFinite(num) && num >= 0 && num <= 1 ? num : null;
  if (st.threshold === threshold) return;
  st.observer?.disconnect();
  st.observer = null;
  st.threshold = threshold;
  st.visibilityBlocked = threshold !== null;
  if (threshold === null || typeof IntersectionObserver !== 'function') return;
  st.observer = new IntersectionObserver(entries => {
    if (st.retired || st.threshold !== threshold || !el.isConnected) return;
    const entry = entries[entries.length - 1];
    st.visibilityBlocked = !entry.isIntersecting || entry.intersectionRatio <= 0 || entry.intersectionRatio < threshold;
    mediaSyncPlayback(el, st);
  }, { threshold: [0, Math.max(Number.EPSILON, threshold)] });
  st.observer.observe(el);
}

function mediaSync(el, props = {}) {
  const st = mediaState(el);
  if (st.retired) return;
  const prev = st.applied;
  st.props = props;
  const srcChanged = props.src !== prev.src;
  if ('muted' in props) {
    const muted = !!props.muted;
    if (el.muted !== muted) el.muted = muted;
  }
  if ('disablepictureinpicture' in props || 'allowsPictureInPicturePlayback' in props) {
    el.disablePictureInPicture = !!props.disablepictureinpicture || props.allowsPictureInPicturePlayback === false;
  }
  for (const [name, low, high] of [['volume', 0, 1], ['playbackRate', 0.25, 4]]) {
    if (!(name in props) || props[name] === prev[name]) continue;
    const v = Number(props[name] ?? 1);
    if (!(v >= low && v <= high)) mediaEmitError(el, 'invalid-value');
    else if (el[name] !== v) { try { el[name] = v; } catch { mediaEmitError(el, 'invalid-value'); } }
  }
  if ('preservesPitch' in props && props.preservesPitch !== prev.preservesPitch) {
    const v = props.preservesPitch !== false;
    if ('preservesPitch' in el) el.preservesPitch = v;
  }
  if ('currentTime' in props && (props.currentTime !== prev.currentTime || (srcChanged && props.currentTime != null))) {
    const v = props.currentTime == null ? 0 : Number(props.currentTime);
    if (!Number.isFinite(v) || v < 0) mediaEmitError(el, 'invalid-value');
    else if (!el.readyState) st.seek = v;
    else if (el.currentTime !== v) { try { el.currentTime = v; } catch { mediaEmitError(el, 'invalid-value'); } }
  }
  mediaSyncVisibility(el, st);
  mediaSyncPlayback(el, st);
  st.applied = { ...props };
}

function mediaSyncAll() {
  for (const el of [...mediaMounted]) el.isConnected ? mediaSyncPlayback(el, mediaStates.get(el)) : mediaUnmount(el);
}

function mediaUnmount(node) {
  const st = mediaStates.get(node);
  if (st) {
    st.retired = true;
    st.observer?.disconnect();
    st.observer = null;
    if (st.onMeta) node.removeEventListener('loadedmetadata', st.onMeta);
    // Pausing alone leaves the last frame and buffered ranges available on the detached element.
    node.removeAttribute('src');
    node.load();
    mediaStates.delete(node);
    mediaMounted.delete(node);
  }
  if (node.children) for (const child of node.children) mediaUnmount(child);
}

function mediaDestroyAll() {
  for (const el of [...mediaMounted]) mediaUnmount(el);
}

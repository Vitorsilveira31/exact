// Pay-for-use HTML media (<video> and <audio>) playback and transition controller.
// Emitted only by publications whose plan contains a Video/Audio node; 0 B otherwise.
const mediaStates = new Map();
const mediaErrorCodes = [null, 'aborted', 'network', 'decode', 'src-not-supported'];
// What an element does before its first command. A person can have changed it since.
const mediaInitial = { volume: 1, playbackRate: 1, currentTime: 0 };
let mediaHidden = false, mediaVisibilityHooked = false;

function mediaErrorCode(el) {
  return mediaErrorCodes[el?.error?.code] || 'error';
}

function mediaInactive(el) {
  return mediaHidden || !el.isConnected || !!el.closest('[inert],[hidden],[data-route-top="false"]');
}

function mediaEmitError(el, code) {
  const fn = el._mediaError;
  if (typeof fn === 'function') fn({ target: el, mediaError: code, stopPropagation() {} });
}

function mediaSet(el, name, value) {
  if (el[name] !== value) try { el[name] = value; } catch { mediaEmitError(el, 'invalid-value'); }
}

function mediaState(el) {
  let st = mediaStates.get(el);
  if (!st) {
    st = { props: {}, applied: mediaInitial, threshold: null, visibilityBlocked: false };
    st.onMeta = () => {
      if (st.retired || st.seek === undefined) return;
      const target = st.seek;
      st.seek = undefined;
      mediaSet(el, 'currentTime', target);
    };
    el.addEventListener('loadedmetadata', st.onMeta);
    mediaStates.set(el, st);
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
      /*media.early{*/
      // A press in the log can show again what an earlier one hid. What all of them leave counts.
      queueMicrotask(() => {
        if (el.paused || !mediaInactive(el)) return;
        el.pause();
        st.inactivePaused = true;
      });
      /*}else{*/
      el.pause();
      st.inactivePaused = true;
      /*}media.early*/
    }
    if (props.paused !== undefined) st.paused = true;
    return;
  }
  const resume = st.inactivePaused && el.hasAttribute('autoplay');
  st.inactivePaused = false;
  if (props.paused === undefined) {
    st.paused = undefined;
    if (resume) mediaPlay(el, st);
    return;
  }
  const paused = !!props.paused || st.visibilityBlocked;
  if (paused !== st.paused || props.src !== st.applied.src) {
    st.paused = paused;
    /*media.early{*/
    // An early event of this source tells what the element already does. A choice that a person
    // made after this command stays.
    if (el._load?.plays || paused === el._early) return;
    /*}else{*//*}media.early*/
    /*media.auto{*/
    // A start by `autoplay` counts until the first command. No action hears of it later, nor of
    // the stop that undoes it.
    el._early = undefined;
    if (el._load) el._load.given = true;
    if (paused && st.applied === mediaInitial && !el.paused) el.addEventListener('pause', e => {
      if (st.props.src === props.src) e.stopImmediatePropagation();
    }, { once: true, capture: true });
    /*}else{*//*}media.auto*/
    if (paused) el.pause();
    else mediaPlay(el, st);
  }
}

function mediaSyncVisibility(el, st) {
  const props = st.props;
  const num = Number(props.playbackVisibilityThreshold ?? NaN);
  const threshold = props.paused !== undefined && Number.isFinite(num) && num >= 0 && num <= 1 ? num : null;
  if (st.threshold === threshold) return;
  st.observer?.disconnect();
  st.observer = null;
  st.threshold = threshold;
  st.visibilityBlocked = threshold !== null;
  /*media.early{*/
  // What already plays goes on until the first report.
  if (el._early !== undefined) st.visibilityBlocked = false;
  /*}else{*//*}media.early*/
  if (threshold === null || typeof IntersectionObserver !== 'function') return;
  st.observer = new IntersectionObserver(entries => {
    if (st.retired || st.threshold !== threshold || !el.isConnected) return;
    const entry = entries[entries.length - 1];
    st.visibilityBlocked = !entry.isIntersecting || entry.intersectionRatio <= 0 || entry.intersectionRatio < threshold;
    /*media.early{*/
    // A play that the script let stand ends out of view.
    if (st.visibilityBlocked && !el.paused) st.paused = undefined;
    /*}else{*//*}media.early*/
    mediaSyncPlayback(el, st);
  }, { threshold: [0, Math.max(Number.EPSILON, threshold)] });
  st.observer.observe(el);
}

function mediaSync(el, props = {}) {
  const st = mediaState(el);
  if (st.retired) return;
  const prev = st.applied;
  st.props = props;
  const srcChanged = 'src' in prev && props.src !== prev.src;
  /*media.loads{*/
  if (srcChanged) {
    el._load = {};
    el._early = undefined;
  }
  /*}else{*//*}media.loads*/
  const changed = name => name in props && (prev === mediaInitial ? props[name] ?? prev[name] : props[name]) !== prev[name];
  if ('muted' in props) mediaSet(el, 'muted', !!props.muted);
  if ('disablepictureinpicture' in props || 'allowsPictureInPicturePlayback' in props) {
    el.disablePictureInPicture = !!props.disablepictureinpicture || props.allowsPictureInPicturePlayback === false;
  }
  for (const [name, least, most] of [['volume', 0, 1], ['playbackRate', 0.25, 4]]) {
    if (!changed(name)) continue;
    const v = Number(props[name] ?? 1);
    if (v >= least && v <= most) mediaSet(el, name, v);
    else mediaEmitError(el, 'invalid-value');
  }
  if ('preservesPitch' in props && 'preservesPitch' in el) mediaSet(el, 'preservesPitch', props.preservesPitch !== false);
  // An early event tells where its element was, not where it should go, unless its action takes
  // another source. A command leaves an element where a person moved it later.
  if ((changed('currentTime') || srcChanged && props.currentTime != null)/*media.times{*/ && (srcChanged || !el._load?.moves && props.currentTime !== el._early)/*}else{*//*}media.times*/) {
    const v = props.currentTime == null ? 0 : Number(props.currentTime);
    if (!Number.isFinite(v) || v < 0) mediaEmitError(el, 'invalid-value');
    else if (!el.readyState) st.seek = v;
    else mediaSet(el, 'currentTime', v);
  }
  mediaSyncVisibility(el, st);
  mediaSyncPlayback(el, st);
  st.applied = { ...props };
}

function mediaSyncAll() {
  for (const [el, st] of [...mediaStates]) el.isConnected ? mediaSyncPlayback(el, st) : mediaUnmount(el);
}

function mediaUnmount(node) {
  const st = mediaStates.get(node);
  if (st) {
    st.retired = true;
    st.observer?.disconnect();
    node.removeEventListener('loadedmetadata', st.onMeta);
    // Pausing alone leaves the last frame and buffered ranges available on the detached element.
    node.removeAttribute('src');
    node.load();
    mediaStates.delete(node);
  }
  if (node.children) for (const child of node.children) mediaUnmount(child);
}

function mediaDestroyAll() {
  for (const el of [...mediaStates.keys()]) mediaUnmount(el);
}

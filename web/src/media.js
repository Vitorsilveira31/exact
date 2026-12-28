// Pay-for-use HTML media (<video> and <audio>) playback and transition controller.
// Emitted only by publications whose plan contains a Video/Audio node; 0 B otherwise.
const mediaStates = new Map();
const mediaErrorCodes = [null, 'aborted', 'network', 'decode', 'src-not-supported'];
// What an element does before its first command. A person can have changed it since.
const mediaInitial = { volume: 1, playbackRate: 1, currentTime: 0 };
let mediaHidden = false, mediaVisibilityHooked = false;

/*media.listed{*/
// A browser chooses among several files once. It has to choose again after a turn that gave one of
// them another address, which can be the first turn, with a stored value.
new MutationObserver(list => {
  for (const el of new Set(list.map(e => e.target.parentNode))) {
    const st = mediaStates.get(el);
    if (!st || st.retired) continue;
    el.load();
    st.paused = undefined;
    mediaSync(el, st.props, true);
  }
}).observe(r, { subtree: true, attributeFilter: ['src'] });
/*}else{*//*}media.listed*/

function mediaErrorCode(el) {
  return mediaErrorCodes[el?.error?.code] || 'error';
}

/*picture{*/
function currentPicture() {
  // A detached video leaves its shadow tree while the document still owns the window.
  return r.getRootNode().pictureInPictureElement ?? document.pictureInPictureElement;
}

function pictureError(el, name) {
  const detail = typeof name === 'string' && name ? name : 'UnknownError';
  const event = new CustomEvent('pictureinpictureerror', { detail });
  const st = mediaStates.get(el);
  if (st && !st.retired) el.dispatchEvent(event);
  else el._pictureError?.(event);
}

// Start during the press. Removal and app commands share the same browser window.
let pendingPicture;
function queuePicture(run) {
  const done = pendingPicture ? pendingPicture.then(run) : run();
  pendingPicture = done;
  done.then(() => {
    if (pendingPicture === done) pendingPicture = null;
  });
  return done;
}

async function exitPicture(el) {
  if (el !== currentPicture()) return;
  if (typeof document.exitPictureInPicture !== 'function') return pictureError(el, 'NotSupportedError');
  try {
    await document.exitPictureInPicture();
  } catch (error) {
    pictureError(el, error?.name);
  }
}

function trackPictureExit(st, done) {
  st.closing = done;
  done.then(() => { if (st.closing === done) st.closing = null; });
  return done;
}

function closePicture(el, st, removing = false) {
  if (!(removing && st.requests)) {
    if (st.closing) return st.closing;
    if (el !== currentPicture()) return;
  }
  return trackPictureExit(st, queuePicture(() => exitPicture(el)));
}

/*}else{*//*}picture*/

/*picture-command{*/
function requestPicture(id, key) {
  focusById(id, key, el => {
    const st = mediaStates.get(el);
    if (!st) return;
    st.requests = (st.requests || 0) + 1;
    queuePicture(async () => {
      try {
        if (el.localName !== 'video' || el.srcObject || !document.pictureInPictureEnabled || typeof el.requestPictureInPicture !== 'function') {
          return pictureError(el, 'NotSupportedError');
        }
        const settled = new Promise(resolve => { st.onPicture = resolve; });
        await el.requestPictureInPicture();
        if (el !== currentPicture()) {
          // Give a queued browser event one task. A canceled presentation may send none.
          globalThis.setTimeout(st.onPicture, 0);
          await settled;
        }
      } catch (error) {
        pictureError(el, error?.name);
      } finally {
        st.onPicture = null;
        st.requests--;
      }
    });
  });
}

function exitCurrentPicture() {
  queuePicture(async () => {
    const el = currentPicture();
    const st = mediaStates.get(el);
    if (st) await trackPictureExit(st, exitPicture(el));
  });
}
/*}else{*//*}picture-command*/

/*media.seek{*/
// Moves a player each time an action asks. One without metadata moves when it has them.
function mediaSeek([id, seconds], key) {
  focusById(id, key, el => {
    const st = mediaStates.get(el);
    if (!st || !Number.isFinite(seconds)) return;
    /*media.times{*/
    // The person moved the player after the press that the log now replays.
    if (el._load?.moves) return;
    /*}else{*//*}media.times*/
    st.seek = Math.max(0, seconds);
    if (el.readyState) st.onMeta();
  });
}
/*}else{*//*}media.seek*/

/*media.background{*/
// A player that nobody can hear stops when the page is hidden.
function mediaContinues(el) {
  return !el.muted && el.volume > 0 && (/*media.sounds*/mediaStates.get(el)?.props.policy === 'continuesIfPossible');
}
/*}else{*//*}media.background*/

/*media.session{*/
// The system's controls name the audible player that started last.
let mediaShown, mediaWords;
function mediaShow(el, st) {
  const heard = !el.paused && !el.muted && el.volume > 0;
  const started = heard && !st.heard;
  st.heard = heard;
  const { metadata } = st.props, words = JSON.stringify(metadata);
  if (!navigator.mediaSession || (el === mediaShown ? words === mediaWords : !started)) return;
  [mediaShown, mediaWords] = [el, words];
  let info = null;
  if (metadata) {
    const { artwork, ...rest } = metadata;
    try {
      info = new MediaMetadata({ ...rest, artwork: artwork ? [{ src: artwork }] : [] });
    } catch {
      // The address is not a URL.
      info = new MediaMetadata(rest);
    }
  }
  navigator.mediaSession.metadata = info;
}
/*}else{*//*}media.session*/

function mediaInactive(el) {
  return mediaHidden/*picture{*/ && el !== currentPicture()/*}else{*//*}picture*//*media.background{*/ && !mediaContinues(el)/*}else{*//*}media.background*/ || !el.isConnected || !!el.closest('[inert],[hidden],[data-route-top="false"]');
}

function mediaEmitError(el, code) {
  el._mediaError?.({ target: el, mediaError: code, stopPropagation() {} });
}

/*media.routes{*/
// A route can paint both a proposed page and the restored page before history refuses it.
let mediaBatch;
/*}else{*//*}media.routes*/
function mediaInvalid(el, name, value) {
  /*media.routes{*/
  if (mediaBatch !== undefined) {
    (mediaBatch ??= []).push([el, name, value]);
    return;
  }
  /*}else{*//*}media.routes*/
  const st = mediaStates.get(el);
  if (!st || st.retired) return;
  // A later command can return to the same invalid value before this task ends.
  const errors = st.errors ??= {};
  const revision = errors[name] = (errors[name] ?? 0) + 1;
  queueMicrotask(() => {
    if (errors[name] === revision && !st.retired && el.isConnected && mediaSame(st.applied[name], value))
      mediaEmitError(el, 'invalid-value');
  });
}

// A value that is not a number equals itself here, and 0 equals -0.
function mediaSame(a, b) {
  return a === b || (a !== a && b !== b);
}

function mediaSet(el, name, value) {
  if (el[name] !== value) try { el[name] = value; } catch { mediaInvalid(el, name, mediaStates.get(el).props[name]); }
}

/*media.part{*/
// A video with `startTime` or `endTime` plays one part of its file: `st.part` is its start and
// end in seconds, and `st.next` the part that follows it. When it has played, `st.over` is the time
// at which the player rests. Times count to the millisecond.
function mediaPart(el, st, props, srcChanged) {
  const part = [Number(props.startTime ?? 0), Number(props.endTime ?? Infinity)];
  if (!(part[0] >= 0 && part[1] > part[0])) {
    if (st.wrong !== (st.wrong = String(part))) mediaInvalid(el, 'endTime', props.endTime);
    return;
  }
  st.wrong = undefined;
  const same = other => other[0] === part[0] && other[1] === part[1];
  if (!srcChanged && st.part) {
    if (same(st.next ?? st.part)) return;
    st.next = undefined;
    if (same(st.part)) return;
    if (!el.paused && !props.paused && el.readyState) {
      st.next = part;
      return;
    }
  }
  // The browser can have started the first part before this script ran.
  const begun = !st.part && el.currentTime >= part[0] && el.currentTime < part[1];
  // At the end of the file the app hears `pause` and `ended` before this script does.
  const goesOn = (st.over || el.ended) && !srcChanged && !props.paused && !st.paused;
  // The published page leaves the start of an `autoplay` to this script.
  if (!st.part && el.autoplay && props.paused === undefined) el.play().catch(() => {});
  [st.part, st.next] = [part];
  if (!begun) mediaGo(el, st);
  if (goesOn) mediaPlay(el, st);
}

function mediaGo(el, st) {
  st.over = 0;
  st.seek = st.part[0];
  if (el.readyState) st.onMeta();
}

function mediaNext(el, st) {
  const end = st.part[1];
  [st.part, st.next] = [st.next];
  if (Math.abs(st.part[0] - end) > 0.001) mediaGo(el, st);
}

// A move to a time in the next part starts that part at once.
function mediaWithin(el, st, time) {
  if (st.next && time >= st.next[0] && time < st.next[1]) [st.part, st.next] = [st.next];
  const [start, end] = st.part;
  // As at the end of a file, Play then starts the part again.
  st.over = el.paused && time >= end ? end - 0.001 : 0;
  return st.over || Math.max(start && start + 0.001, Math.min(time, end - 0.001));
}

function mediaEnd(el, st, time) {
  const ended = () => el.dispatchEvent(new Event('ended'));
  if (st.next) {
    mediaNext(el, st);
    ended();
  } else if (el.loop) mediaGo(el, st);
  else {
    // A busy page can show frames after the part before it hears of one.
    const end = st.part[1], late = time >= end;
    st.over = late ? end - 0.001 : time + 0.001;
    // As at the end of a file, `pause` comes first.
    el.addEventListener('pause', ended, { once: true });
    el.pause();
    // Firefox reports a frame before it shows it.
    if (late || el.currentTime < time) el.currentTime = st.over;
  }
}

function mediaWatch(el, st) {
  // `step` is the time of one frame.
  let last, step = 0;
  const look = (time, ahead = step) => {
    if (!st.part || st.over || el.seeking || el.paused) return;
    const [start, end] = st.part, { duration } = el;
    // This frame is the last one if the next has no place in the part. The browser itself ends or
    // repeats a part that ends with the file.
    if (time + ahead >= Math.min(end, duration) - 0.001 && (end < duration || st.next || el.loop && start)) mediaEnd(el, st, time);
  };
  // A browser that rounds its times can report the start of the part up to 0.1 s early.
  const outside = time => time < st.part[0] - 0.2 || time >= st.part[1];
  // The system's controls can move a player at rest out of its part, Firefox can show a frame more
  // after a pause, and WebKit can lose the picture of a move. WebKit then shows none for another move
  // within that frame, so every second one goes two frames back. In a file with few frames the one at
  // the start of the part can have a much earlier time, so the moves end.
  let timer, tries = 0;
  const rest = wait => {
    clearTimeout(timer);
    timer = setTimeout(() => {
      if (st.retired || !st.part || !el.paused || el.seeking || el.readyState < 2) return;
      const { over } = st;
      if (!outside(el.currentTime) && !outside(last) && !(over && !(over - last < step + 0.01))) tries = 0;
      else if (tries++ < 4) {
        if (over) el.currentTime = tries % 2 ? over : Math.max(st.part[0], over - 2 * step);
        else mediaGo(el, st);
      }
    }, wait);
  };
  const frame = (now, { mediaTime }) => {
    if (st.retired) return;
    // The first report after a move can still be of an old frame, and WebKit loses the picture of a
    // second move that comes before the picture of the first.
    const wait = last === undefined ? 250 : 0, passed = mediaTime - last;
    if (passed > 0 && passed < (step || 0.2)) step = passed;
    last = mediaTime;
    if (el.paused) rest(wait);
    look(mediaTime);
    el.requestVideoFrameCallback(frame);
  };
  el.requestVideoFrameCallback?.(frame);
  // A page that shows no frames, such as a hidden one, still hears the time.
  el.addEventListener('timeupdate', () => look(el.currentTime, 0));
  el.addEventListener('seeking', () => {
    last = undefined;
    // The browser repeated the whole file, or the system's controls moved the player.
    if (st.part && !el.paused && outside(el.currentTime)) mediaGo(el, st);
  });
  el.addEventListener('seeked', () => rest(250));
  // Another file can have longer or shorter frames.
  el.addEventListener('emptied', () => { last = undefined; step = tries = 0; });
  el.addEventListener('ended', () => {
    if (!st.part || !el.ended) return;
    // A file with few frames ends before the time of one frame is known.
    if (st.next && !st.paused) {
      mediaNext(el, st);
      mediaPlay(el, st);
    } else st.over = el.duration - 0.001;
  });
  // The system can start a player that stands at the end of its part. A player that stands at the
  // last frame does not report it again.
  el.addEventListener('play', () => { st.over ? mediaGo(el, st) : last && look(last); });
}
/*}else{*//*}media.part*/

function mediaState(el) {
  let st = mediaStates.get(el);
  if (!st) {
    st = { props: {}, applied: mediaInitial, threshold: null, visibilityBlocked: false };
    st.onMeta = () => {
      if (st.retired || st.seek === undefined) return;
      const target = st.seek;
      st.seek = undefined;
      mediaSet(el, 'currentTime', /*media.part{*/st.part ? mediaWithin(el, st, target) : /*}else{*//*}media.part*/target);
    };
    el.addEventListener('loadedmetadata', st.onMeta);
    mediaStates.set(el, st);
    /*media.part{*/if (el.localName === 'video') mediaWatch(el, st);/*}else{*//*}media.part*/
    /*media.listed{*/
    // The browser tells each file that does not play, and not the player that none is left.
    el.addEventListener('error', e => {
      if (e.target !== el && e.target === el.lastElementChild && !st.retired) mediaEmitError(el, 'src-not-supported');
    }, true);
    /*}else{*//*}media.listed*/
    /*media.session{*/
    for (const type of ['play', 'pause', 'volumechange']) el.addEventListener(type, () => st.retired || mediaShow(el, st));
    /*}else{*//*}media.session*/
    /*picture{*/
    if (el.localName === 'video') {
      const pictureChanged = event => {
        st.onPicture?.();
        if (st.retired && event.type === 'enterpictureinpicture') closePicture(el, st);
        else mediaSyncPlayback(el, st);
      };
      el.addEventListener('enterpictureinpicture', pictureChanged);
      el.addEventListener('leavepictureinpicture', pictureChanged);
    }
    /*}else{*//*}picture*/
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
  /*media.part{*/if (st.over) mediaGo(el, st);/*}else{*//*}media.part*/
  el.play()?.catch(err => {
    if (!st.retired && !st.paused && err?.name === 'NotAllowedError') mediaEmitError(el, 'not-allowed');
  });
}

function mediaSyncPlayback(el, st) {
  if (st.retired) return;
  const props = st.props;
  /*media.auto{*/
  // The page's own `paused` undoes a start by `autoplay`. No action hears of it, nor of the stop.
  if (props.paused && st.applied === mediaInitial && !el._load?.plays) {
    if (!el.paused) {
      const undone = new AbortController();
      for (const type of ['play', 'playing', 'pause', 'emptied']) el.addEventListener(type, e => {
        e.stopImmediatePropagation();
        if (type === 'pause' || type === 'emptied') undone.abort();
      }, { capture: true, signal: undone.signal });
    }
    el._early = undefined;
    if (el._load) el._load.stop = 0;
    el.pause();
  }
  /*}else{*//*}media.auto*/
  if (mediaInactive(el)) {
    /*media.early{*/
    // A press in the log can show again what an earlier one hid. What all of them leave counts,
    // so the last command no longer tells what the element does.
    if (!el.paused) {
      st.paused = undefined;
      return queueMicrotask(() => {
        /*picture{*/if (mediaInactive(el)) closePicture(el, st);/*}else{*//*}picture*/
        if (el.paused || !mediaInactive(el)) return;
        el.pause();
        st.inactivePaused = true;
        if (st.props.paused !== undefined) st.paused = true;
      });
    }
    /*picture{*/closePicture(el, st);/*}else{*//*}picture*/
    /*}else{*/
    /*picture{*/closePicture(el, st);/*}else{*//*}picture*/
    if (!el.paused) {
      el.pause();
      st.inactivePaused = true;
    }
    /*}media.early*/
    // A part that has played does not play again when the element returns.
    if (props.paused !== undefined/*media.part{*/ && !st.over/*}else{*//*}media.part*/) st.paused = true;
    return;
  }
  const resume = st.inactivePaused && el.hasAttribute('autoplay');
  st.inactivePaused = false;
  if (props.paused === undefined) {
    st.paused = undefined;
    if (resume) mediaPlay(el, st);
    return;
  }
  const paused = !!props.paused || props.src === '' || st.visibilityBlocked/*picture{*/ && el !== currentPicture()/*}else{*//*}picture*/;
  if (paused !== st.paused || props.src !== st.applied.src) {
    st.paused = paused;
    /*media.early{*/
    const load = el._load;
    // A start from before a stop of the page reaches no action. `stop` counts the later choices.
    if (paused && load) load.stop = load.plays | 0;
    // An early event of this source tells what the element already does. A choice that a person
    // made after this command stays.
    if (load?.plays || paused === el._early) return;
    // A later press in the log can ask for the opposite. What the last one leaves counts.
    queueMicrotask(() => {
      if (st.retired || st.paused !== paused) return;
      if (paused) el.pause();
      else mediaPlay(el, st);
    });
    /*}else{*/
    if (paused) el.pause();
    else mediaPlay(el, st);
    /*}media.early*/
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

function mediaSync(el, props = {}/*media.listed{*/, again/*}else{*//*}media.listed*/) {
  const st = mediaState(el);
  if (st.retired) return;
  const prev = st.applied;
  st.props = props;
  let srcChanged = /*media.listed{*/again || /*}else{*//*}media.listed*/'src' in prev && props.src !== prev.src;
  if (props.src === '' && el.hasAttribute('src')) {
    // Without this load the browser keeps the file.
    el.removeAttribute('src');
    el.load();
  }
  /*media.loads{*/
  // The first command can be for a source that the page had stored, not for the published one.
  if (prev === mediaInitial) srcChanged = 'src' in props && props.src != (el._load?.src ?? el.getAttribute('src'));
  if (srcChanged) {
    el._load = {};
    el._early = undefined;
  }
  /*}else{*//*}media.loads*/
  const changed = name => name in props && !mediaSame(prev === mediaInitial ? props[name] ?? prev[name] : props[name], prev[name]);
  if ('muted' in props) mediaSet(el, 'muted', !!props.muted);
  if ('disablepictureinpicture' in props || 'allowsPictureInPicturePlayback' in props) {
    el.disablePictureInPicture = !!props.disablepictureinpicture || props.allowsPictureInPicturePlayback === false;
  }
  for (const [name, least, most] of [['volume', 0, 1], ['playbackRate', 0.25, 4]]) {
    if (!changed(name)) continue;
    const v = Number(props[name] ?? 1);
    if (v >= least && v <= most) {
      if (name === 'playbackRate') {
        // The first write can precede the listener. A new source starts at the default speed.
        /*media.rate{*/if (prev === mediaInitial) el._initialRate = el.playbackRate;/*}else{*//*}media.rate*/
        el.defaultPlaybackRate = v;
      }
      mediaSet(el, name, v);
    }
    else mediaInvalid(el, name, props[name]);
  }
  if ('preservesPitch' in props && 'preservesPitch' in el) mediaSet(el, 'preservesPitch', props.preservesPitch !== false);
  /*media.times{*/
  // The browser moves the playhead before it queues seeking. Protect that choice
  // through replay, without blocking a later command from the live page.
  if (prev === mediaInitial && !srcChanged && el.seeking && !el._load?.moves) {
    const load = el._load ??= {};
    load.moves = 1;
    el.addEventListener('seeking', () => load.moves = 0, { once: true });
  }
  /*}else{*//*}media.times*/
  /*media.part{*/
  if (st.part || 'startTime' in props || 'endTime' in props) mediaPart(el, st, props, srcChanged);
  /*}else{*//*}media.part*/
  const timeChanged = changed('currentTime');
  if (timeChanged || srcChanged && props.currentTime != null) {
    const v = props.currentTime == null ? 0 : Number(props.currentTime);
    if (!Number.isFinite(v) || v < 0) { if (timeChanged) mediaInvalid(el, 'currentTime', props.currentTime); }
    // A replayed update can describe an old position. Only a new source or a later command
    // should move a player again.
    else /*media.times{*/if (srcChanged || !el._load?.moves && props.currentTime !== el._early) /*}else{*//*}media.times*/{
      // `durationchange` can choose a time before `loadedmetadata` applies the one that waits.
      st.seek = v;
      if (el.readyState) st.onMeta();
    }
  }
  /*media.early{*/
  // A start whose event is still on its way counts like one in the log. Where `autoplay` can
  // start the element, the pointer or the focus on it tells that a person did.
  const begun = prev === mediaInitial && !srcChanged && !el.paused && el._early === undefined/*media.auto{*/ && (!el.autoplay || /*media.user-start*/)/*}else{*//*}media.auto*/;
  if (begun) (el._load ??= {}).plays = 1;
  /*}else{*//*}media.early*/
  mediaSyncVisibility(el, st);
  mediaSyncPlayback(el, st);
  /*media.early{*/
  if (begun) el._load.plays = 0;
  /*}else{*//*}media.early*/
  st.applied = { ...props };
  /*media.session{*/mediaShow(el, st);/*}else{*//*}media.session*/
}

function mediaSyncAll() {
  for (const [el, st] of [...mediaStates]) /*leaving{*/if (!isLeaving(el)) /*}else{*//*}leaving*/el.isConnected ? mediaSyncPlayback(el, st) : mediaUnmount(el);
}

/*modal{*/
// A dialog that opens or closes can do so without a turn of the app, and changes whether an `inert`
// ancestor stops what plays in it.
r.addEventListener('toggle', e => { if (e.target.localName === 'dialog') mediaSyncAll(); }, true);
/*}else{*//*}modal*/

function mediaUnmount(node) {
  const st = mediaStates.get(node);
  // A closing picture keeps its entry until the browser returns the window.
  if (st/*picture{*/ && !st.retired/*}else{*//*}picture*/) {
    st.retired = true;
    /*media.session{*/
    if (node === mediaShown) {
      mediaShown = null;
      navigator.mediaSession.metadata = null;
    }
    /*}else{*//*}media.session*/
    st.observer?.disconnect();
    node.removeEventListener('loadedmetadata', st.onMeta);
    /*picture{*/
    const closing = closePicture(node, st, true);
    if (closing) {
      node.pause();
      closing.then(release);
    } else release();
    function release() {
    /*}else{*//*}picture*/
      // Pausing alone leaves the last frame and buffered ranges available on the detached element.
      node.removeAttribute('src');
      /*media.listed{*/node.replaceChildren();/*}else{*//*}media.listed*/
      node.load();
      mediaStates.delete(node);
    /*picture{*/}/*}else{*//*}picture*/
  }
  if (node.children) for (const child of node.children) mediaUnmount(child);
}

function mediaDestroyAll() {
  for (const el of [...mediaStates.keys()]) mediaUnmount(el);
}

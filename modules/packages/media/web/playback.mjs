// `playbackLevel(id)` of `@exact/media`: how loud a playing `audio` is at the moment that is heard.
// It decodes the sound's file beside the player and looks the peak up at the player's time. The
// player keeps its own output: through Web Audio it would fall silent without a running
// `AudioContext`, and WebKit plays an 8 kHz file in silence there.

export const PACKAGE_ID = "@exact/media";
export const SLICE_NAME = "playback";
export const MAX_SECONDS = 10 * 60;
const RATE = 44100;
const PEAKS_PER_SECOND = 100;
const PERIOD_MS = 60;

function unavailable(message) {
  return Object.assign(new Error(`playbackLevel ${message}`), {code: "Unavailable"});
}

function checkLength(seconds) {
  if (seconds > MAX_SECONDS)
    throw unavailable(`reads a sound of at most ${MAX_SECONDS / 60} minutes, and no live stream`);
}

async function peaksOf(source, seconds, signal) {
  // Chromium gives its own recordings an endless length until they have played.
  if (seconds !== Infinity || !source.startsWith("blob:")) checkLength(seconds);
  let decoded;
  try {
    const response = await fetch(source, {signal});
    if (!response.ok) throw Error(response.status);
    decoded = await new OfflineAudioContext(1, 1, RATE).decodeAudioData(await response.arrayBuffer());
  } catch (cause) {
    throw unavailable(`could not read ${source}. Another site has to allow it with CORS (${cause.message})`);
  }
  checkLength(decoded.duration);
  const size = RATE / PEAKS_PER_SECOND;
  const channels = Array.from({length: decoded.numberOfChannels}, (_, i) => decoded.getChannelData(i));
  const peaks = new Float32Array(Math.ceil(decoded.length / size));
  for (let at = 0; at < peaks.length; at++) {
    // The page stays responsive between two parts of ten seconds.
    if (at % (10 * PEAKS_PER_SECOND) === 0) {
      await new Promise(done => setTimeout(done));
      signal.throwIfAborted();
    }
    for (const samples of channels)
      for (let i = at * size, end = Math.min(i + size, samples.length); i < end; i++)
        peaks[at] = Math.max(peaks[at], Math.abs(samples[i]));
  }
  return peaks;
}

/** Starts to read a file; `peaks` or `failure` is set later. */
function startRead(source, seconds) {
  const control = new AbortController(), read = {source, stop: () => control.abort()};
  peaksOf(source, seconds, control.signal)
    .then(peaks => { read.peaks = peaks; }, failure => { read.failure = failure; });
  return read;
}

/** The peak of the last period before the player's time and since `from`, at the element's own volume. */
function levelAt(sound, peaks, from) {
  const end = Math.floor(sound.currentTime * PEAKS_PER_SECOND);
  const count = Math.ceil((PERIOD_MS / 1000) * PEAKS_PER_SECOND * sound.playbackRate);
  let peak = 0;
  for (let i = Math.max(end - count + 1, Math.floor(from * PEAKS_PER_SECOND)); i <= end; i++) peak = Math.max(peak, peaks[i] ?? 0);
  return Math.min(1, peak) * sound.volume;
}

export function createPlaybackSession(context = {}) {
  async function* playbackLevel({signal, options: {id}}) {
    const root = context.root ?? document;
    // In a row or a page of `routes`, the element's id is the name, "@" and a key.
    const named = sound => sound.id === id || sound.id.startsWith(id + "@");
    // Where the last jump in each sound led. What lies before it is not heard.
    const jumps = new WeakMap();
    let read, heard, last, time, still = 0;
    const jumped = ({target}) => jumps.set(target, target.currentTime);
    const emptied = ({target}) => {
      jumps.delete(target);
      if (target !== heard || read?.peaks) return;
      read?.stop();
      read = undefined;
    };
    root.addEventListener("seeking", jumped, true);
    root.addEventListener("emptied", emptied, true);
    try {
      while (!signal.aborted) {
        const playing = [...root.querySelectorAll("audio")].filter(sound => !sound.paused);
        const sound = playing.find(named);
        const source = sound?.readyState ? sound.currentSrc : undefined;
        // A pause ends an unfinished read and keeps a finished or failed one.
        if (source !== read?.source && (source || !(read.peaks || read.failure))) {
          read?.stop();
          read = source && startRead(source, sound.duration);
          heard = sound;
        }
        // A player that waits for data is not paused, but its time stands still. WebKit's `readyState`
        // does not tell.
        still = sound?.currentTime === time ? still + 1 : 0;
        time = sound?.currentTime;
        const level = read?.failure ??
          (source && read.peaks && !sound.muted && still < 4 ? levelAt(sound, read.peaks, jumps.get(sound) ?? 0) : 0);
        // Another sound that plays can get this id. A sound can start while the page takes the level.
        const look = nextLook(root, signal, playing.length ? PERIOD_MS : 0);
        // The page takes an error as a failure that the next level clears.
        if (level !== last) yield last = level;
        await look;
      }
    } finally {
      read?.stop();
      root.removeEventListener("seeking", jumped, true);
      root.removeEventListener("emptied", emptied, true);
    }
  }
  return {packageId: PACKAGE_ID, sliceName: SLICE_NAME, playbackLevel};
}

/** Resolves after `ms`, or without `ms` when a sound starts to play or drops its file. Neither event bubbles. */
function nextLook(root, signal, ms) {
  return new Promise(resolve => {
    const events = ms ? [] : ["play", "emptied"];
    const done = () => {
      clearTimeout(timer);
      for (const name of events) root.removeEventListener(name, done, true);
      signal.removeEventListener("abort", done);
      resolve();
    };
    const timer = ms && setTimeout(done, ms);
    for (const name of events) root.addEventListener(name, done, true);
    signal.addEventListener("abort", done);
    if (signal.aborted) done();
  });
}

/** Web host module-loader entrypoint. */
export function implementation(context = {}) {
  return createPlaybackSession(context);
}

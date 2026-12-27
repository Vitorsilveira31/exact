// Keep playback, seeks, errors and native controls in the shared browser
// host. The C program owns requested values and consumes browser events.
globalThis.exact ??= { views: new Map() };
await import('../../host/web/media-glue.js');

const handlers = ['play', 'pause', 'error', 'timeupdate', 'durationchange'];
const properties = ['controls', 'autoplay', 'muted', 'loop', 'playsinline', 'preload', 'paused', 'currentTime'];

export function video(ex, memory, read, write, refresh, el, i) {
  let local;
  const props = Object.fromEntries(properties.map(key => [key, null]));
  el.exactMedia = { props, handlers };
  function send(kind, number = 0, message = '') {
    ex.ex_set_time(performance.now());
    if (!ex.ex_video_event(i, kind, number, message ? write(message) : 0)) return false;
    refresh();
    return true;
  }
  const report = payload => {
    const [name, value] = payload.split('\n');
    return send(handlers.indexOf(name) + 1, name === 'error' ? 0 : Number(value), name === 'error' ? value : '');
  };
  el.addEventListener('fullscreenchange', () => send(6, +(document.fullscreenElement === el)));
  if (EXACT_SHARED) el.addEventListener('loadedmetadata', () => send(7));
  el.addEventListener('webkitbeginfullscreen', () => send(6, 1));
  el.addEventListener('webkitendfullscreen', () => send(6, 0));
  function fullscreen() {
    if (el.requestFullscreen) el.requestFullscreen().catch(() => send(6, 0));
    else if (el.webkitEnterFullscreen) el.webkitEnterFullscreen();
    else send(6, 0);
  }
  function update() {
    const src = read(ex.ex_text(i));
    if (props.preload && el.preload !== props.preload) el.preload = props.preload;
    if (src !== props.src) {
      props.src = src;
      const ptr = ex.ex_asset_data(i);
      if (ptr) {
        const bytes = memory.subarray(ptr, ptr + ex.ex_asset_size(i));
        local ??= URL.createObjectURL(new Blob([bytes], { type: 'video/mp4' }));
        el.src = local;
      } else if (/^https:\/\//i.test(src)) el.src = src;
      else {
        el.removeAttribute('src');
        el.load();
      }
    }
    globalThis.exact.installMedia(el, report);
  }
  function dispose() {
    globalThis.exact.removeMedia(el);
    el.pause();
    el.removeAttribute('src');
    el.load();
    if (local) URL.revokeObjectURL(local);
  }
  return { update, fullscreen, dispose };
}

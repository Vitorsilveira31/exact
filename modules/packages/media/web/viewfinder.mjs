// The Viewfinder view of `@exact/media` on the web. It holds the camera while a person can see it,
// and `takePhoto` keeps the part of the picture that it shows.

// Each is a wish: a device without that camera uses another one.
const picture = (facingMode) => ({ facingMode, width: { ideal: 1920 }, height: { ideal: 1080 } });

const refuse = (code, message, reason = 'failed') => Object.assign(new Error(message), { code, reason });

function refusal(error) {
  // A `DOMException` has a number as its `code`.
  if (typeof error.code === 'string') return error;
  switch (error.name) {
    case 'NotAllowedError':
      return refuse('PermissionDenied', 'Allow the camera for this page in the browser.', 'denied');
    case 'NotReadableError':
      return refuse('CameraUnavailable', 'Another app may be using the camera.', 'busy');
    case 'NotFoundError':
    case 'OverconstrainedError':
      return refuse('CameraUnavailable', 'This device has no camera.', 'missing');
  }
  console.error(error);
  return refuse('CameraUnavailable', 'The camera did not start. Another app may be using it.');
}

// A page that opens with the view asks for the camera at the first press, not as it loads.
// `press` is aborted by that press, by a photo and by the end of the view.
async function pressed(document, press) {
  const { signal } = press;
  const { permissions, userActivation } = navigator;
  if (!userActivation || userActivation.hasBeenActive) return;
  // A browser that cannot say whether the camera is allowed may show its question, so it waits too.
  const answer = await permissions?.query({ name: 'camera' }).catch(() => null);
  if ((answer && answer.state !== 'prompt') || userActivation.hasBeenActive || signal.aborted) return;
  await new Promise((done) => {
    signal.addEventListener('abort', done);
    // A screen reader can click without a pointer or a key.
    for (const type of ['pointerup', 'keydown', 'click']) {
      document.addEventListener(type, () => press.abort(), { capture: true, signal });
    }
  });
}

class Viewfinder {
  shown = false;
  sized = false;
  press = new AbortController();
  // The camera that was asked for, or false.
  running = false;
  // The camera that could not run. It waits for a photo or for a change of `facingMode`.
  refused = null;
  mirrored = false;
  // The role that the view gave itself.
  named = false;

  constructor({ element, props, events, implementation }) {
    this.element = element;
    this.events = events;
    this.finders = implementation.finders;
    this.document = element.ownerDocument;
    const video = (this.video = this.document.createElement('video'));
    video.muted = video.playsInline = video.disablePictureInPicture = true;
    video.style.cssText = 'display:block;width:100%;height:100%';
    // It cuts off what the zoom moves out of the view.
    const frame = (this.frame = this.document.createElement('div'));
    frame.style.cssText = 'width:100%;height:100%;overflow:hidden;border-radius:inherit;transition:visibility 1ms';
    frame.append(video);
    element.append(frame);
    this.sync = this.sync.bind(this);
    // The transition reports a `visibility` that the view inherits.
    frame.addEventListener('transitionend', this.sync);
    this.name();
    this.labels = new MutationObserver(() => this.name());
    this.labels.observe(element, { attributeFilter: ['aria-label'] });
    this.document.addEventListener('visibilitychange', this.sync);
    this.covers = new MutationObserver(this.sync);
    this.covers.observe(this.document, { subtree: true, attributes: true, attributeFilter: ['inert', 'hidden'] });
    this.screen = new IntersectionObserver((entries) => {
      this.shown = entries.at(-1).isIntersecting;
      this.sync();
    });
    this.screen.observe(element);
    // `IntersectionObserver` reports a view without an area as on screen too.
    this.size = new ResizeObserver(([{ contentRect }]) => {
      this.sized = contentRect.width * contentRect.height > 0;
      this.sync();
    });
    this.size.observe(element);
    this.finders.add(this);
    this.setProps(props);
  }

  setProps({ active, src, facingMode, 'object-fit': fit, zoom }) {
    this.active = active !== 'false' && active !== false;
    this.facing = facingMode ?? 'environment';
    this.video.style.objectFit = this.fit = fit ?? 'cover';
    this.zoom = Math.min(20, Math.max(1, Number(zoom) || 1));
    if (src !== this.src) {
      if (this.src) this.discard();
      this.src = src;
      if (src && src === this.still?.url) {
        const image = this.document.createElement('img');
        image.alt = '';
        image.style.cssText = 'display:block;width:100%;height:100%';
        image.style.objectFit = this.fit;
        image.src = src;
        this.frame.replaceChildren(image);
      } else {
        this.frame.replaceChildren(this.video);
        if (src) {
          this.discard();
          this.events.emit('unavailable', 'expired');
        }
      }
    }
    this.draw();
    this.sync();
  }

  discard() {
    this.still?.release();
    this.still = null;
  }

  destroy() {
    this.finders.delete(this);
    this.document.removeEventListener('visibilitychange', this.sync);
    this.labels.disconnect();
    this.covers.disconnect();
    this.screen.disconnect();
    this.size.disconnect();
    this.press.abort();
    this.shown = false;
    this.sync();
    this.discard();
    this.frame.remove();
  }

  // A screen reader passes over the label of an element without a role.
  name() {
    const { element } = this, label = element.getAttribute('aria-label');
    if (label && !element.hasAttribute('role')) {
      element.setAttribute('role', 'img');
      this.named = true;
    } else if (!label && this.named) {
      if (element.getAttribute('role') === 'img') element.removeAttribute('role');
      this.named = false;
    }
  }

  visible() {
    return this.active && !this.src && this.shown && this.sized && !this.document.hidden && !this.element.closest('[inert],[hidden]')
      && getComputedStyle(this.frame).visibility === 'visible';
  }

  // A camera's own zoom needs a second permission, and its steps differ between devices.
  draw() {
    const { mirrored, video, zoom } = this;
    video.style.transform = mirrored || zoom > 1 ? `scale(${mirrored ? -zoom : zoom}, ${zoom})` : '';
  }

  sync() {
    const visible = this.visible();
    if (!visible || this.facing !== this.refused) this.refused = null;
    const wanted = visible && !this.refused && this.facing;
    if (wanted && !this.running && [...this.finders].some(f => f.running)) {
      if (!this.waiting) this.events.emit('unavailable', 'busy');
      this.waiting = true;
      return;
    }
    this.waiting = false;
    if (wanted === this.running) return;
    this.running = wanted;
    // Many phones open one camera at a time.
    this.run?.abort();
    this.video.srcObject = null;
    this.mirrored = false;
    this.draw();
    if (!wanted) {
      // The same update can stop capture before it selects the picture for review.
      const still = this.still;
      if (still) queueMicrotask(() => {
        if (!this.src && !this.running && this.still === still) this.discard();
      });
      for (const next of this.finders) if (next.waiting) next.sync();
      return;
    }
    this.error = null;
    this.run = new AbortController();
    const { signal } = this.run;
    this.ready = Promise.race([
      this.start(signal),
      new Promise(done => signal.addEventListener('abort', done, { once: true })),
    ]);
  }

  async start(signal) {
    try {
      if (!isSecureContext) throw refuse('CameraUnavailable', 'Open this page over HTTPS to use the camera.');
      if (!navigator.mediaDevices?.getUserMedia) {
        throw refuse('CameraUnavailable', 'This browser cannot open the camera.');
      }
      await pressed(this.document, this.press);
      if (signal.aborted) return;
      const stream = await navigator.mediaDevices.getUserMedia({ video: picture(this.facing) });
      const end = () => stream.getTracks().forEach((track) => track.stop());
      if (signal.aborted) return end();
      signal.addEventListener('abort', end);
      this.video.srcObject = stream;
      const [track] = stream.getVideoTracks();
      track.onended = () => this.fail(signal, refuse('CameraUnavailable', 'The camera stopped.'));
      // People expect a mirror. A webcam does not say which way it faces.
      this.mirrored = (track.getSettings?.().facingMode ?? this.facing) === 'user';
      this.draw();
      await this.video.play();
      // A browser can play before it knows the size of the picture.
      if (!this.video.videoWidth) await new Promise((done) => {
        this.video.addEventListener('resize', done, { once: true });
        signal.addEventListener('abort', done);
      });
    } catch (error) {
      if (!signal.aborted) this.fail(signal, refusal(error));
    }
  }

  fail(signal, error) {
    if (signal.aborted) return;
    this.refused = this.running;
    this.error = error;
    this.sync();
    this.events.emit('unavailable', error.reason ?? 'failed');
  }

  /** The visible part of the picture as a JPEG, upright and without the mirror. */
  async photo() {
    // A press on the shutter asks again after a refusal.
    this.refused = null;
    this.press.abort();
    this.sync();
    // Another camera can replace the one that is starting.
    for (let ready; ready !== this.ready; ) await (ready = this.ready);
    if (this.error) throw this.error;
    const { videoWidth, videoHeight, clientWidth, clientHeight, srcObject } = this.video;
    if (!srcObject || !videoWidth || !videoHeight || !clientWidth || !clientHeight) throw refuse('CameraUnavailable', 'The camera is off.');
    const fill = this.fit === 'cover' ? Math.max : Math.min;
    const scale = this.zoom * fill(clientWidth / videoWidth, clientHeight / videoHeight);
    const width = Math.min(videoWidth, clientWidth / scale), height = Math.min(videoHeight, clientHeight / scale);
    const canvas = this.document.createElement('canvas');
    canvas.width = Math.round(width);
    canvas.height = Math.round(height);
    const left = (videoWidth - width) / 2, top = (videoHeight - height) / 2;
    canvas.getContext('2d').drawImage(this.video, left, top, width, height, 0, 0, canvas.width, canvas.height);
    const blob = await new Promise((done) => canvas.toBlob(done, 'image/jpeg', 0.92));
    if (this.video.srcObject !== srcObject) throw refuse('CameraUnavailable', 'The camera is off.');
    if (!blob) throw refuse('CameraUnavailable', 'The camera gave no picture.');
    return blob;
  }
}

export const roster = { 'exact-viewfinder': { view: Viewfinder } };

// The barcode-scanner view of `@exact/barcode-scanner` on the web. `FORMATS` comes from the schema.

// The camera misses a code in some frames, so a code is gone only after this time.
const ABSENCE = 1000;
// Reading more often finds nothing sooner and costs battery.
const PAUSE = 100;
// A plain `facingMode` is a wish: a device without that camera uses another one.
const picture = (facingMode) => ({ facingMode, width: { ideal: 1280 }, height: { ideal: 720 } });

// Chrome reads codes itself on some systems. It says so by the formats it lists.
async function builtin(formats) {
  try {
    const known = await BarcodeDetector.getSupportedFormats();
    // Some systems report UPC-A as EAN-13.
    if (!formats.every((f) => known.includes(f) || (f === 'upc_a' && known.includes('ean_13')))) return;
    const detector = new BarcodeDetector({ formats: formats.filter((f) => known.includes(f)) });
    return { read: (video) => detector.detect(video), close() {} };
  } catch {}
}

// Every other browser loads the decoder, which reads in a worker.
function decoder(formats) {
  const worker = new Worker(new URL('@decoder', import.meta.url), { type: 'module' });
  let answer, failed;
  const fail = () => {
    failed = Error('The code reader did not load.');
    answer?.reject(failed);
  };
  worker.onmessage = ({ data }) => (data ? answer?.resolve(data) : fail());
  worker.onerror = fail;
  return {
    async read(video) {
      const picture = await createImageBitmap(video);
      if (failed) throw failed;
      return new Promise((resolve, reject) => {
        answer = { resolve, reject };
        worker.postMessage({ picture, formats }, [picture]);
      });
    },
    close() {
      worker.terminate();
      answer?.resolve([]);
    },
  };
}

function refusal(error) {
  switch (error.name) {
    case 'NotAllowedError':
      return { reason: 'denied', message: 'Allow the camera for this page in the browser to scan a code.' };
    case 'NotFoundError':
    case 'OverconstrainedError':
      return { reason: 'missing', message: 'This device has no camera.' };
    // The errors of this file have their own sentences.
    case 'Error':
      return { reason: 'failed', message: error.message };
  }
  console.error(error);
  return { reason: 'failed', message: 'The camera did not start. Another app may be using it.' };
}

class Scanner {
  active = false;
  shown = false;
  // The camera that was asked for, or false.
  running = false;
  // The camera that could not run. It waits for a change of `active` or `facing`.
  refused = null;
  mirrored = false;
  lit = false;
  // Tells the answers of this start from those of an earlier one.
  turn = 0;
  // When each code was last in the picture, and when the last picture was read.
  seen = new Map();
  last = 0;

  constructor({ element, props, events }) {
    this.element = element;
    this.events = events;
    this.document = element.ownerDocument;
    const video = (this.video = this.document.createElement('video'));
    video.muted = video.playsInline = video.disablePictureInPicture = true;
    video.style.cssText = 'display:block;width:100%;height:100%;object-fit:cover;border-radius:inherit';
    element.append(video);
    this.sync = this.sync.bind(this);
    this.document.addEventListener('visibilitychange', this.sync);
    this.covers = new MutationObserver(this.sync);
    this.covers.observe(this.document, {
      subtree: true, attributes: true, attributeFilter: ['inert', 'hidden'],
    });
    // A closed dialog draws nothing, and neither does a view that is scrolled away.
    this.screen = new IntersectionObserver(([...entries]) => {
      this.shown = entries.at(-1).isIntersecting;
      this.sync();
    });
    this.screen.observe(element);
    this.setProps(props);
  }

  setProps({ active, facing, formats, torch }) {
    this.active = active ?? true;
    this.facing = facing ?? 'environment';
    this.torch = torch ?? false;
    const wanted = formats ?? FORMATS;
    if (String(wanted) !== String(this.formats)) this.closeReader();
    this.formats = wanted;
    this.sync();
    this.light();
  }

  destroy() {
    this.active = false;
    this.sync();
    this.document.removeEventListener('visibilitychange', this.sync);
    this.covers.disconnect();
    this.screen.disconnect();
    this.video.remove();
  }

  sync() {
    if (!this.active || this.facing !== this.refused) this.refused = null;
    const wanted = this.active && !this.refused && this.shown && !this.document.hidden &&
      !this.element.closest('[inert],[hidden]') && this.facing;
    if (wanted === this.running) return;
    this.running = wanted;
    this.turn++;
    // Many phones open one camera at a time.
    this.stop();
    if (wanted) this.start(this.turn);
  }

  stop() {
    this.closeReader();
    this.lit = false;
    this.stream?.getTracks().forEach((track) => track.stop());
    this.stream = this.video.srcObject = null;
    this.mirrored = false;
    this.video.style.transform = '';
  }

  async start(turn) {
    const stopped = () => turn !== this.turn;
    this.seen.clear();
    try {
      if (!isSecureContext) throw Error('Open this page over HTTPS to scan a code.');
      if (!navigator.mediaDevices?.getUserMedia) throw Error('This browser cannot open the camera.');
      const stream = await navigator.mediaDevices.getUserMedia({ video: picture(this.facing) });
      if (stopped()) return stream.getTracks().forEach((track) => track.stop());
      this.stream = this.video.srcObject = stream;
      const [track] = stream.getVideoTracks();
      // People expect a mirror. A webcam does not say which way it faces.
      this.mirrored = this.facing === 'user' && track.getSettings?.().facingMode !== 'environment';
      if (this.mirrored) this.video.style.transform = 'scaleX(-1)';
      const lost = new Promise((_, reject) => {
        track.onended = () => reject(Error('The camera stopped.'));
      });
      this.light();
      await Promise.race([lost, this.scan(stopped)]);
    } catch (error) {
      if (stopped()) return;
      this.refused = this.running;
      this.sync();
      this.events.emit('unavailable', refusal(error));
    }
  }

  async scan(stopped) {
    await this.video.play();
    while (!stopped()) {
      await new Promise((resolve) => setTimeout(resolve, PAUSE));
      if (stopped()) return;
      if (!this.reader) {
        const formats = this.formats;
        // Both names belong to one kind of code, and a system can use either.
        const either = formats.some((f) => f === 'ean_13' || f === 'upc_a') ? ['ean_13', 'upc_a'] : [];
        const kinds = [...new Set([...formats, ...either])];
        const reader = (await builtin(kinds)) ?? decoder(kinds);
        if (stopped() || formats !== this.formats) {
          reader.close();
          continue;
        }
        this.reader = reader;
      }
      const { reader, video } = this;
      const { videoWidth } = video;
      const codes = await reader.read(video);
      // A phone can turn meanwhile, and then the corners belong to the earlier picture.
      if (reader === this.reader && videoWidth === video.videoWidth) this.found(codes);
    }
  }

  closeReader() {
    this.reader?.close();
    this.reader = null;
  }

  light() {
    const track = this.stream?.getVideoTracks()[0];
    if (this.lit === this.torch || !track?.getCapabilities?.().torch) return;
    this.lit = this.torch;
    track.applyConstraints({ advanced: [{ torch: this.torch }] }).catch(() => {});
  }

  // Reports the wanted codes that were not in the picture a moment ago.
  found(codes) {
    const now = performance.now();
    // A code from the last picture is still there, however long the reading took.
    for (const [code, at] of this.seen) if (at !== this.last && now - at > ABSENCE) this.seen.delete(code);
    this.last = now;
    const { videoWidth, videoHeight, clientWidth, clientHeight } = this.video;
    // The picture covers the inside of the view, and its middle stays in the middle.
    const scale = Math.max(clientWidth / videoWidth, clientHeight / videoHeight);
    const style = getComputedStyle(this.element);
    const inset = (side) => parseFloat(style['padding' + side]) + parseFloat(style[`border${side}Width`]);
    const innerLeft = inset('Left'), innerTop = inset('Top');
    const left = innerLeft + (clientWidth - videoWidth * scale) / 2;
    const top = innerTop + (clientHeight - videoHeight * scale) / 2;
    for (const code of codes) {
      const { rawValue, format } = this.name(code);
      if (!this.formats.includes(format)) continue;
      let cornerPoints = code.cornerPoints.map(({ x, y }) => ({ x: x * scale + left, y: y * scale + top }));
      if (this.mirrored) {
        cornerPoints = cornerPoints.map(({ x, y }) => ({ x: 2 * innerLeft + clientWidth - x, y }));
        // The top right corner of an upright code is now at the top left.
        if (cornerPoints.length === 4) cornerPoints = [1, 0, 3, 2].map((i) => cornerPoints[i]);
      }
      const xs = cornerPoints.map((p) => p.x), ys = cornerPoints.map((p) => p.y);
      const x = Math.min(...xs), y = Math.min(...ys);
      const width = Math.max(...xs) - x, height = Math.max(...ys) - y;
      const middle = { x: x + width / 2 - innerLeft, y: y + height / 2 - innerTop };
      if (middle.x < 0 || middle.y < 0 || middle.x > clientWidth || middle.y > clientHeight) continue;
      const key = format + ' ' + rawValue, known = this.seen.has(key);
      this.seen.set(key, now);
      if (!known) {
        this.events.emit('detect', { rawValue, format, boundingBox: { x, y, width, height }, cornerPoints });
      }
    }
  }

  // An EAN-13 code that starts with 0 is also a UPC-A code.
  name({ rawValue, format }) {
    const long = format === 'upc_a' && rawValue.length === 12 ? '0' + rawValue : rawValue;
    if (format !== 'upc_a' && (format !== 'ean_13' || !long.startsWith('0'))) return { rawValue, format };
    return this.formats.includes('upc_a')
      ? { rawValue: long.slice(1), format: 'upc_a' }
      : { rawValue: long, format: 'ean_13' };
  }
}

export const roster = { 'barcode-scanner': { view: Scanner } };

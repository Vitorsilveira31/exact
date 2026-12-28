const constraints = front => ({video: {facingMode: {ideal: front ? 'user' : 'environment'}}, audio: false});

function stop(stream) {
  for (const track of stream?.getTracks() ?? []) track.stop();
}

export async function requestCamera() {
  try {
    stop(await navigator.mediaDevices.getUserMedia(constraints(false)));
    return true;
  } catch {
    return false;
  }
}

class CameraPreview {
  constructor({element, events, props}) {
    this.element = element;
    this.document = element.ownerDocument;
    this.events = events;
    this.document.addEventListener('visibilitychange', this.visibility);
    this.setProps(props);
  }

  visibility = () => {
    if (this.photo) return;
    if (this.document.hidden) this.close();
    else this.open();
  };

  setProps({front = false} = {}) {
    if (this.front === front) return;
    this.front = front;
    if (!this.photo) this.open();
  }

  show(kind) {
    const layer = this.document.createElement(kind);
    layer.style.cssText = 'width:100%;height:100%;object-fit:cover;display:block';
    this.element.append(layer);
    return layer;
  }

  open() {
    this.close();
    if (this.document.hidden) return;
    const video = this.video = this.show('video');
    video.muted = true;
    video.playsInline = true;
    this.live = false;
    this.ready = this.start(video);
    this.events.emit('phase', 'starting');
  }

  async start(video) {
    try {
      const {mediaDevices} = this.document.defaultView.navigator;
      const stream = await mediaDevices.getUserMedia(constraints(this.front));
      if (this.video !== video) return stop(stream);
      video.srcObject = stream;
      await video.play();
      if (this.video !== video) return;
      this.live = true;
      this.events.emit('phase', 'live');
    } catch {
      if (this.video !== video) return;
      this.close();
      this.events.emit('unavailable', 'Camera unavailable');
    }
  }

  command(name) {
    if (name === 'retake' && this.photo) {
      this.photo.remove();
      this.photo = null;
      this.open();
    } else if (name === 'shutter' && this.live) {
      const video = this.video;
      if (!video.videoWidth || !video.videoHeight) return;
      const photo = this.show('canvas');
      photo.width = video.videoWidth;
      photo.height = video.videoHeight;
      try {
        photo.getContext('2d').drawImage(video, 0, 0);
      } catch {
        photo.remove();
        this.events.emit('unavailable', 'Cannot capture a frame');
        return;
      }
      this.photo = photo;
      this.close();
      this.events.emit('phase', 'review');
    }
  }

  close() {
    this.live = false;
    if (!this.video) return;
    stop(this.video.srcObject);
    this.video.srcObject = null;
    this.video.remove();
    this.video = null;
  }

  destroy() {
    this.document.removeEventListener('visibilitychange', this.visibility);
    this.close();
    this.photo?.remove();
  }
}

export const roster = { 'camera-preview': { view: CameraPreview } };

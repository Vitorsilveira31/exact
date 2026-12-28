// The audio thread loads this same file, so the page's policy needs no other script.
if (globalThis.registerProcessor) registerProcessor("exact-microphone", class extends AudioWorkletProcessor {
  block = new Float32Array(1024);
  filled = 0;
  process([[heard]]) {
    if (!heard) return true;
    this.block.set(heard, this.filled);
    this.filled += heard.length;
    if (this.filled === this.block.length) {
      this.port.postMessage(this.block, [this.block.buffer]);
      this.block = new Float32Array(1024);
      this.filled = 0;
    }
    return true;
  }
});

/** The last two seconds of samples, on the clock of performance.now(). */
function recent(rate) {
  const ring = new Float32Array(rate * 2);
  let start = 0, taken = 0, written = 0, missed = 0, zero, before, since;
  /** The next sample does not follow the last one. */
  function cut() {
    missed += written - taken;
    start = taken = written;
    zero = before = Infinity;
    since = -Infinity;
  }
  cut();
  return {
    cut,
    add(samples, now) {
      const at = written % ring.length, fits = ring.length - at;
      ring.set(samples.subarray(0, fits), at);
      ring.set(samples.subarray(fits), 0);
      written += samples.length;
      // A message can be late but never early. The least delay of the last second or two gives the
      // time of sample zero, also after the device stalls.
      if (now - since >= 1000) {
        before = zero;
        zero = Infinity;
        since = now;
      }
      zero = Math.min(zero, now - written * 1000 / rate);
    },
    read(overlapMs, latencyMs) {
      const oldest = Math.max(start, written - ring.length), fresh = Math.max(taken, oldest);
      const from = fresh < written ? Math.max(oldest, fresh - Math.round(overlapMs * rate / 1000)) : fresh;
      const samples = Float32Array.from({length: written - from}, (_, i) => ring[(from + i) % ring.length]);
      const read = {
        samples: new Uint8Array(samples.buffer), sampleRate: rate, repeated: fresh - from,
        clockMs: samples.length ? Math.min(zero, before) + from * 1000 / rate - latencyMs : null,
        missed: missed + fresh - taken,
      };
      taken = written;
      missed = 0;
      return read;
    },
  };
}

export function implementation(context, host = globalThis) {
  let line, asked = 0;
  // Closing the microphone rejects a resume that still waits.
  const wake = audio => audio.resume().catch(() => {});
  function release({audio, stream, shown}) {
    host.document.removeEventListener("visibilitychange", shown);
    for (const track of stream?.getTracks() ?? []) track.stop();
    void audio.close();
  }
  function closeMicrophone() {
    asked++;
    if (line) release(line);
    line = null;
  }
  return {
    /** The echo canceller also turns the browser's noise suppression and gain control on or off. */
    async openMicrophone({echoCancellation}, {signal} = {}) {
      closeMicrophone();
      const devices = host.navigator?.mediaDevices, ask = asked;
      if (!devices?.getUserMedia || !host.AudioWorkletNode) return "unavailable";
      // Made during the press, or the browser keeps it silent.
      const audio = new host.AudioContext(), next = {audio, stale: false};
      next.shown = () => void (host.document.hidden ? audio.suspend() : wake(audio));
      const awake = wake(audio);
      host.document.addEventListener("visibilitychange", next.shown);
      try {
        await audio.audioWorklet.addModule(import.meta.url);
        const stream = next.stream = await devices.getUserMedia({audio: {echoCancellation,
          noiseSuppression: echoCancellation, autoGainControl: echoCancellation, channelCount: 1}});
        if (ask !== asked || signal?.aborted) throw Error("The microphone was closed");
        const heard = next.heard = recent(audio.sampleRate);
        const node = next.node = new host.AudioWorkletNode(audio, "exact-microphone",
          {numberOfOutputs: 0, channelCount: 1, channelCountMode: "explicit"});
        node.port.onmessage = ({data}) => {
          // A muted track sends silence.
          if (next.track.muted) return;
          // The block across a pause holds samples from before it.
          if (next.stale) heard.cut();
          else heard.add(data, host.performance.now());
          next.stale = false;
        };
        audio.onstatechange = () => { if (audio.state !== "running") next.stale = true; };
        [next.track] = stream.getAudioTracks();
        next.track.onmute = next.track.onunmute = () => { next.stale = true; };
        next.track.onended = () => { if (line === next) closeMicrophone(); };
        next.source = audio.createMediaStreamSource(stream);
        next.source.connect(node);
        line = next;
      } catch (error) {
        release(next);
        switch (error.name) {
          case "NotAllowedError": case "SecurityError": return "denied";
          case "NotFoundError": case "NotReadableError": case "OverconstrainedError": return "unavailable";
        }
        throw error;
      }
      // Without a press the browser holds the sound back, and the resume waits with it.
      await Promise.race([awake, new Promise(done => setTimeout(done, 1000))]);
      if (signal?.aborted && line === next) closeMicrophone();
      if (line !== next) throw Error("The microphone was closed");
      return audio.state === "running" ? "granted" : "paused";
    },
    readMicrophone({overlapMs}) {
      if (!(overlapMs >= 0 && overlapMs <= 1000)) throw RangeError("Repeat 0 to 1000 milliseconds");
      if (!line) return {...recent(0).read(0, 0), state: "closed"};
      const {audio, track, heard} = line;
      // A call can stop the page's sound. It comes back only when asked.
      if (!host.document.hidden && audio.state !== "running") wake(audio);
      const listening = audio.state === "running" && !track.muted;
      const latencyMs = (track.getSettings().latency ?? 0) * 1000;
      return {...heard.read(overlapMs, latencyMs), state: listening ? "listening" : "paused"};
    },
    closeMicrophone,
    destroy: closeMicrophone,
  };
}

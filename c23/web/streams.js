// One transport per active resource. A stream's token changes before the
// previous reader is cancelled. Late events cannot affect a new stream.
const local = '127.0.0.1:4340';
const avcc = 'http://' + local + '/ios/stream.avcc';
const semu = 'ws://' + local + '/android';

export function streams(ex, memory, read, refresh) {
  const active = new Map();
  const buffer = ex.ex_stream_buffer();

  function open(i, token) {
    const url = read(ex.ex_stream_url(i));
    const current = () => active.get(i) === task;
    const task = { token };
    active.set(i, task);
    function end() {
      if (current() && ex.ex_stream_error(i, token, 0) === 2) refresh();
    }
    function receive(bytes) {
      // Keep the message boundary only on the last part. AVCC headers
      // can span any number of HTTP reads, including one byte at a time.
      let offset = 0;
      do {
        if (!current()) return;
        const part = bytes.subarray(offset, offset + 65536);
        memory.set(part, buffer);
        offset += part.length;
        const status = ex.ex_stream_data(i, token, buffer, part.length, +(offset === bytes.length));
        if (!status) return;
        if (status === 2) refresh();
      } while (offset < bytes.length);
    }
    if (url === semu) {
      try {
        const socket = new WebSocket(url);
        socket.binaryType = 'arraybuffer';
        socket.onmessage = event => receive(new Uint8Array(event.data));
        socket.onerror = socket.onclose = end;
        task.stop = () => socket.close();
      } catch {
        queueMicrotask(end);
      }
      return;
    }
    if (url !== avcc && url !== avcc + '?split=1024') {
      queueMicrotask(end);
      return;
    }
    const controller = new AbortController();
    task.stop = () => controller.abort();
    async function pump() {
      const response = await fetch(url, {
        signal: controller.signal, redirect: 'error', credentials: 'omit', cache: 'no-store',
      });
      if (!response.ok || !response.body) return;
      const reader = response.body.getReader();
      try {
        while (current()) {
          const { done, value } = await reader.read();
          if (done) return;
          receive(value);
        }
      } finally {
        reader.releaseLock();
      }
    }
    pump().then(end, end);
  }
  return () => {
    for (let i = 0; i < ex.ex_stream_count(); ++i) {
      const token = ex.ex_stream_token(i);
      const old = active.get(i);
      if (old?.token === token) continue;
      if (old) {
        active.delete(i);
        old.stop?.();
      }
      if (token > 0) open(i, token);
    }
  };
}

export function sources(ex, read, refresh) {
  const pending = new Map();
  const identity = IDENTITY && import('../../apps/process-identity/modules/diagnostics/web/index.mjs');
  let frame;
  async function run(i, request) {
    const { token, controller } = request;
    let bytes, timeout, length = 0, status = 0;
    try {
      const url = new URL(read(ex.ex_request_url(i)));
      const method = read(ex.ex_request_method(i));
      const local = url.href === 'http://127.0.0.1:1/rows';
      const diagnostics = IDENTITY && url.href === 'local:processIdentity';
      if (url.username || url.password || (!local && !diagnostics && url.protocol !== 'https:') || method !== 'GET')
        throw Error('Invalid source URL');
      bytes = new Uint8Array(65535);
      timeout = setTimeout(() => controller.abort(), 15000);
      const headers = { Accept: 'application/json' };
      const response = diagnostics ? Response.json(await (await identity).processIdentity()) : await fetch(url, {
        method, headers, signal: controller.signal, redirect: 'error', credentials: 'omit',
        cache: 'no-store', referrerPolicy: 'no-referrer',
      });
      if (!response.body) throw Error('Source unavailable');
      const reader = response.body.getReader();
      for (;;) {
        const { done, value } = await reader.read();
        if (done) break;
        if (value.byteLength > bytes.length - length) throw Error('Source reply too large');
        bytes.set(value, length);
        length += value.byteLength;
      }
      status = response.status;
    } catch {
      length = 0;
    } finally {
      clearTimeout(timeout);
      controller.abort();
    }
    if (pending.get(i) !== request) return;
    pending.delete(i);
    const ptr = length ? ex.ex_response_buffer() : 0;
    if (length) {
      const buffer = new Uint8Array(ex.memory.buffer, ptr, length + 1);
      buffer.set(bytes.subarray(0, length));
      buffer[length] = 0;
    }
    // Record each completion immediately, but repaint a burst just once.
    if (ex.ex_respond_status(i, token, status, ptr, length) && !frame)
      frame = requestAnimationFrame(() => { frame = 0; refresh(); });
  }
  return () => {
    for (let i = 0; i < ex.ex_request_count(); ++i) {
      const token = ex.ex_request_token(i);
      const previous = pending.get(i);
      if (previous?.token === token) continue;
      previous?.controller.abort();
      pending.delete(i);
      if (token <= 0) continue;
      const request = { token, controller: new AbortController() };
      pending.set(i, request);
      run(i, request);
    }
  };
}

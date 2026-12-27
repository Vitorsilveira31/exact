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
      const studio = url.origin === 'http://127.0.0.1:4740' && !url.search && !url.hash;
      const readBoard = studio && url.pathname === '/board';
      const items = url.origin==='http://127.0.0.1:43189' && !url.search && !url.hash;
      const item = items && /^\/api\/items\/[^/]+$/.test(url.pathname);
      const note = NOTES && url.origin==='https://notes.example' && !url.search && !url.hash &&
        /^\/notes\/[^/]+$/.test(url.pathname);
      const operation = (studio && method === 'POST' &&
        (url.pathname === '/edit' || /^\/(?:select|deselect)\/[^/]+$/.test(url.pathname))) ||
        ((item || note) && method==='PATCH') ||
        (!NOTES && method==='POST' && url.protocol==='https:');
      const local = readBoard || url.href === 'http://127.0.0.1:1/rows' || item ||
        (items && url.pathname==='/api/items');
      const diagnostics = IDENTITY && url.href === 'local:processIdentity';
      const get = method === 'GET' && (NOTES ? note || url.href==='https://notes.example/notes' :
        local || diagnostics || url.protocol === 'https:');
      if (url.username || url.password || !(get || operation))
        throw Error('Invalid source URL');
      bytes = new Uint8Array(RESPONSE_LIMIT);
      timeout = setTimeout(() => controller.abort(), 15000);
      const headers = { Accept: 'application/json' };
      if (ex.ex_request_header) {
        for (let j=0;;++j) {
          const name = read(ex.ex_request_header(i,j,0));
          if (!name) break;
          headers[name] = read(ex.ex_request_header(i,j,1));
        }
      }
      const body = operation ? read(ex.ex_request_body(i)) || undefined : undefined;
      if (body) headers['Content-Type'] = 'application/json';
      // The Studio server installs a same-origin fetch wrapper in <head>.
      // Session authorization is entirely owned by that wrapper.
      const response = diagnostics ? Response.json(await (await identity).processIdentity()) : await window.fetch(url, {
        method, headers, body, signal: controller.signal, redirect: 'error', credentials: 'omit',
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

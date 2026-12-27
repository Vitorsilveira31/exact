// Keep the C snapshot format opaque to the host. Enqueue writes in order,
// copying the data before C renders the next update or stages a socket frame.
function result(request) {
  return new Promise((resolve, reject) => {
    request.onsuccess = () => resolve(request.result);
    request.onerror = () => reject(request.error);
  });
}

export async function open(ex, memory, read, write, refresh) {
  const url = read(ex.ex_socket_url());
  if (url && !/^ws:\/\/127\.0\.0\.1:\d+$/.test(url)) throw Error('Expected the local message fixture');
  const request = indexedDB.open('exact-large-live-list-' + (url ? 'socket' : 'fixture'), 1);
  request.onupgradeneeded = () => request.result.createObjectStore('messages');
  const db = await result(request);
  const stored = await result(db.transaction('messages').objectStore('messages').get('snapshot'));
  let version;
  if (stored !== undefined) {
    if (!(stored instanceof Uint8Array) || stored.length > 4 * 1024 * 1024)
      throw Error('Invalid message snapshot');
    const ptr = ex.ex_store_buffer();
    memory.set(stored, ptr);
    if (!ex.ex_store_load(ptr, stored.length)) throw Error('Cannot load message snapshot');
    version = ex.ex_store_version();
  } else {
    const random = crypto.getRandomValues(new Uint8Array(16));
    ex.ex_store_client(write(Array.from(random, n => n.toString(16).padStart(2, '0')).join('')));
  }

  const connect = url && socket(ex, memory, read, write, refresh, url);
  return items => {
    if (version !== ex.ex_store_version()) {
      const size = ex.ex_store_size(), ptr = ex.ex_store_data();
      if (!size) throw Error('Cannot save message snapshot');
      const tx = db.transaction('messages', 'readwrite');
      tx.objectStore('messages').put(memory.slice(ptr, ptr + size), 'snapshot');
      tx.onabort = () => { version = undefined; throw tx.error; };
      version = ex.ex_store_version();
    }
    while (read(ex.ex_effect_kind()) === 'scrollIntoView') {
      const { id, key, block } = JSON.parse(read(ex.ex_effect_args()));
      ex.ex_effect_pop();
      items.find(item => item?.el.id === id)?.records?.reveal(key, block);
    }
    if (connect) connect();
  };
}

function socket(ex, memory, read, write, refresh, url) {
  const encoder = new TextEncoder();
  let current = 0, channel;
  return () => {
    const token = ex.ex_socket_token();
    if (token !== current) {
      channel?.close();
      current = token;
      if (!token) return;
      channel = new WebSocket(url);
      function dispatch({ type, data }) {
        if (current !== token) return;
        let ptr = 0;
        if (type === 'message') {
          const bytes = typeof data === 'string' && encoder.encode(data);
          if (!bytes || bytes.length >= 16384 || bytes.includes(0)) {
            channel.close();
            type = 'error';
          } else {
            ptr = ex.ex_response_buffer();
            memory.set(bytes, ptr);
            memory[ptr + bytes.length] = 0;
          }
        }
        if (ex.ex_socket_event(token, write(type), ptr)) refresh();
      }
      for (const type of ['open', 'message', 'error', 'close']) channel.addEventListener(type, dispatch);
    }
    if (!token || channel.readyState !== WebSocket.OPEN) return;
    let frame;
    while ((frame = read(ex.ex_socket_frame()))) {
      channel.send(frame);
      ex.ex_socket_pop();
    }
  };
}

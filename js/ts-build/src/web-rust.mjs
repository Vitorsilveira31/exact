// Calls the app's Rust sources in a worker and makes the HTTP requests they return. A slow source
// leaves the page responsive (LLP 1177.023 D1). The bytes of a call are those of `logic/abi/src/lib.rs`.
import { checkOrigin, fetch as sendFile } from './__exact_http.mjs';

const ABI = 12;
const MAX_MESSAGE = 16 * 1024 * 1024;
// By source: the types of its arguments and the type of its answer. A type is the tag of a value,
// with its element type or its named fields where it has them.
const sources = __EXACT_RUST_SOURCES__;
const OTHER_WORK = {
  5: 'storage', 7: 'a surface capture', 8: 'a surface restore', 9: 'a stream', 10: 'a long poll',
  11: 'a WebSocket', 13: 'a preload', 14: 'a prefetch', 15: 'a held reply', 16: 'a canvas capture',
  17: 'a canvas capture',
};
const encoder = new TextEncoder();
const decoder = new TextDecoder('utf-8', {fatal: true, ignoreBOM: true});

class Writer {
  chunks = [];
  size = 0;
  raw(bytes) { this.chunks.push(bytes); this.size += bytes.length; }
  number(kind, width, value) {
    const view = new DataView(new ArrayBuffer(width));
    view['set' + kind](0, value, true);
    this.raw(new Uint8Array(view.buffer));
  }
  u8(value) { this.number('Uint8', 1, value); }
  u32(value) { this.number('Uint32', 4, value); }
  bytes(bytes) { this.u32(bytes.length); this.raw(bytes); }
  string(text) { this.bytes(encoder.encode(text)); }
  value(type, value) {
    const tag = type[0] ?? type;
    if (tag === 5 && value == null) return this.u8(4);
    this.u8(tag);
    if (tag === 0) this.number('Float64', 8, value);
    else if (tag === 1) this.u8(value ? 1 : 0);
    else if (tag === 2) this.string(value);
    else if (tag === 5) this.value(type[1], value);
    else if (tag === 6) {
      this.u32(value.length);
      for (const item of value) this.value(type[1], item);
    } else if (tag === 7) {
      this.u32(type[1].length);
      for (const [name, field] of type[1]) this.value(field, value[name]);
    }
  }
  finish(spare = 0) {
    if (this.size + spare > MAX_MESSAGE) throw new RangeError('A call to a Rust source holds at most 16 MiB');
    const bytes = new Uint8Array(this.size);
    let at = 0;
    for (const chunk of this.chunks) { bytes.set(chunk, at); at += chunk.length; }
    return bytes;
  }
}

class Reader {
  at = 0;
  constructor(bytes) { this.data = bytes; this.view = new DataView(bytes.buffer); }
  number(kind, width) {
    const value = this.view['get' + kind](this.at, true);
    this.at += width;
    return value;
  }
  u8() { return this.number('Uint8', 1); }
  u32() { return this.number('Uint32', 4); }
  u64() { return Number(this.number('BigUint64', 8)); }
  bytes() {
    const end = this.u32() + this.at;
    if (end > this.data.length) throw new RangeError('A Rust reply ended early');
    const bytes = this.data.subarray(this.at, end);
    this.at = end;
    return bytes;
  }
  string() { return decoder.decode(this.bytes()); }
  value(type) {
    const expected = type[0] ?? type, tag = this.u8();
    if (tag === 4 && expected === 5) return null;
    if (tag !== expected) throw new TypeError('the Rust answer does not have the declared type');
    if (tag === 0) return this.number('Float64', 8);
    if (tag === 1) return this.u8() === 1;
    if (tag === 2) return this.string();
    if (tag === 3) return undefined;
    if (tag === 5) return this.value(type[1]);
    const count = this.u32();
    if (tag === 6) {
      const items = [];
      for (let i = 0; i < count; i++) items.push(this.value(type[1]));
      return items;
    }
    if (count !== type[1].length) throw new TypeError('the Rust record does not have the declared fields');
    return Object.fromEntries(type[1].map(([name, field]) => [name, this.value(field)]));
  }
}

// A page that shows counts these seconds. A call that takes them all never returns.
const SECONDS = 60;
let opening, worker, stopped, reject;
let turn = Promise.resolve();

// The module can hold state that a new one would not have, so nothing replaces it (LLP 1177.023 §5.1).
function stop(why) {
  stopped ??= new Error('The Rust module stopped until the page reloads: ' + why);
  worker?.terminate();
  reject?.(stopped);
}

function ask(message) {
  if (stopped) throw stopped;
  let left = SECONDS;
  const clock = setInterval(() => {
    if (!document.hidden && --left === 0) stop(`a call took ${SECONDS} seconds`);
  }, 1000);
  return new Promise((resolve, refuse) => {
    reject = refuse;
    worker.onmessage = ({data}) => data.ended === undefined ? resolve(data.output) : stop(data.ended);
    worker.postMessage(message, [message.buffer ?? message]);
  }).finally(() => {
    clearInterval(clock);
    reject = undefined;
  });
}

function dispatch(input) {
  const reply = turn.then(() => ask(input));
  turn = reply.catch(() => {});
  return reply;
}

async function open() {
  const response = await globalThis.fetch(new URL('./exact-rust.wasm', import.meta.url), {integrity: __EXACT_RUST_INTEGRITY__});
  if (!response.ok) throw new Error('Cannot load the Rust module: status ' + response.status);
  const bytes = await response.arrayBuffer();
  /*login*/__exactLogin.signal.throwIfAborted();/*login*/
  const text = URL.createObjectURL(new Blob([__EXACT_RUST_WORKER__], {type: 'text/javascript'}));
  try { worker = new Worker(text); } finally { URL.revokeObjectURL(text); }
  worker.onerror = event => {
    event.preventDefault();
    stop(event.message || 'its worker cannot start');
  };
  /*login*/__exactLogin.signal.addEventListener('abort', () => stop('the person signed out'), {once: true});/*login*/
  try {
    if (await dispatch(bytes) !== ABI) throw new Error('build the crate with the Exact release that publishes it');
    const activate = new Writer();
    activate.u32(ABI);
    activate.u8(2);
    answer(await dispatch(activate.finish()), 1, 3);
  } catch (error) {
    stop(error.message);
    throw stopped;
  }
}

const cannot = work => new Error('The web cannot run ' + work + ' for a Rust source');

/** The value of a reply, or the request that it asks for. */
function answer(bytes, kind, type) {
  const reply = new Reader(bytes);
  if (reply.u32() !== ABI || reply.u8() !== kind) throw new Error('The Rust module sent another reply');
  if (kind === 2) {
    reply.u8();
    if (reply.u32()) throw new Error('A Rust source cannot watch a topic on the web');
    reply.u32();
    if (reply.u32()) throw new Error('A Rust source cannot keep a secret on the web');
    if (reply.u32()) throw new Error('A Rust source cannot send on a socket on the web');
    const overloaded = reply.u8(), why = reply.string();
    if (overloaded) throw new Error(why);
  }
  let tag = reply.u8();
  if (tag === 0) return {value: reply.value(type)};
  if (tag >= 2 && tag <= 4) throw new Error(reply.string());
  const request = {};
  if (tag === 12) {
    request.cache = reply.string();
    tag = reply.u8();
  }
  if (tag === 18) {
    request.file = {path: reply.string(), start: reply.u64()};
    if (reply.u8()) request.file.end = reply.u64();
    tag = reply.u8();
  }
  if (tag !== 1 && tag !== 6) throw cannot(OTHER_WORK[tag] ?? 'this work');
  request.ordered = tag === 1;
  request.limit = request.ordered ? MAX_MESSAGE : reply.u32();
  if (request.limit === 0 || request.limit > 64 * 1024 * 1024) {
    throw new Error('Set max_response_bytes of an independent request from 1 byte to 64 MiB');
  }
  if (reply.u8()) throw new Error('The web cannot narrow the grants of one Rust request');
  reply.string();
  request.method = reply.string().toUpperCase();
  request.url = reply.string();
  request.headers = Array.from({length: reply.u32()}, () => [reply.string(), reply.string()]);
  request.body = reply.bytes();
  // An ordered stream has the tag of an ordinary request and adds the names of its protocols.
  if (reply.at < bytes.length) throw cannot(OTHER_WORK[9]);
  if (request.url === 'exact-native:') throw cannot('a native call');
  if (request.url === 'exact-process:') throw cannot('a process');
  return {request};
}

/** The bytes of the reply, or nothing when it has more than `limit`. */
async function readBody(response, limit) {
  const chunks = [], reader = response.body?.getReader();
  let size = 0;
  while (size <= limit) {
    const {done, value} = await reader?.read() ?? {done: true};
    if (done) return new Uint8Array(await new Blob(chunks).arrayBuffer());
    chunks.push(value);
    size += value.length;
  }
  reader?.cancel().catch(() => {});
}

async function sendBytes(url, {method, headers, body}, send) {
  const target = new URL(url, location.href);
  checkOrigin(target);
  const fields = new Headers(headers);
  if (fields.has('content-length')) throw new TypeError('The browser sets Content-Length');
  const response = await send(target, {
    method, headers: fields, body: body.length ? body : undefined, credentials: 'omit',
    /*login*/signal: __exactLogin.signal,/*login*/
  });
  checkOrigin(new URL(response.url));
  return response;
}

/** Make the request and return its outcome, encoded for the next call, which has `room` for it. */
async function perform({method, url, headers, body, file, cache, limit}, room) {
  const NETWORK = 1, REFUSED = 2, NOT_FOUND = 10, LENGTH = 4;
  let outcome = new Writer();
  let failure = REFUSED;
  const send = async (target, init) => {
    failure = NETWORK;
    // Fetch takes `only-if-cached` in this mode alone.
    const mode = cache === 'only-if-cached' ? 'same-origin' : undefined;
    const response = await globalThis.fetch(target, {...init, cache, mode});
    failure = REFUSED;
    return response;
  };
  try {
    const response = file ? await sendFile(url, {method, headers, exactBodyFrom: file}, send)
      : await sendBytes(url, {method, headers, body}, send);
    outcome.u8(0);
    outcome.number('Uint16', 2, response.status);
    const fields = [...response.headers];
    outcome.u32(fields.length);
    for (const field of fields) field.forEach(text => outcome.string(text));
    const most = Math.min(limit, room - outcome.size - LENGTH);
    failure = NETWORK;
    const bytes = await readBody(response, most);
    failure = REFUSED;
    if (!bytes) {
      throw new RangeError(most < 0 ? 'No room is left for the reply' : `The reply is larger than ${most} bytes`);
    }
    outcome.bytes(bytes);
  } catch (error) {
    outcome = new Writer();
    outcome.u8(error.name === 'NotFoundError' ? NOT_FOUND : failure);
    // A message that is too long ends after the last character that fits.
    const message = String(error.message ?? error);
    const text = new Uint8Array(Math.min(3 * message.length, room - 1 - LENGTH));
    outcome.bytes(text.subarray(0, encoder.encodeInto(message, text).written));
  }
  /*login*/__exactLogin.signal.throwIfAborted();/*login*/
  return outcome.finish();
}

// Requests without independent scheduling go out one at a time, in the order that they were asked.
let lane = Promise.resolve();

export async function run(source, args) {
  /*login*/__exactLogin.signal.throwIfAborted();/*login*/
  const [params, type] = sources[source];
  const call = new Writer();
  call.string(source);
  call.u8(6);
  call.u32(params.length);
  params.forEach((param, i) => call.value(param, args[i]));
  // The module gets no target and no secrets.
  call.raw(new Uint8Array(9));
  // A call adds ten bytes to its question and the outcome. A failure without a message takes five.
  const asked = call.finish(15);
  const room = MAX_MESSAGE - asked.length - 10;
  const loading = opening ??= open();
  await loading.catch(error => {
    // A failed download is made again.
    if (opening === loading && !stopped) opening = undefined;
    throw error;
  });
  for (let outcome; ;) {
    const input = new Writer();
    input.u32(ABI);
    input.u8(outcome ? 4 : 3);
    input.raw(asked);
    if (outcome) input.raw(outcome);
    // No socket is open.
    input.raw(new Uint8Array(5));
    const {request, value} = answer(await dispatch(input.finish()), 2, type);
    if (!request) return value;
    if (request.ordered) {
      const turn = lane.then(() => perform(request, room));
      lane = turn.catch(() => {});
      outcome = await turn;
    } else {
      outcome = await perform(request, room);
    }
  }
}

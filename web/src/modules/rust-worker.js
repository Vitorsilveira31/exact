// Runs one session's module, one call at a time (LLP 1172.008.003 D3). Types tell which text of an
// answer is bytes.
let core, types, results;
const utf8 = new TextEncoder(), text = new TextDecoder();
function encoded(key, value) {
  if (!(value instanceof Uint8Array)) return value;
  let bytes = "";
  for (let i = 0; i < value.length; i += 16384) bytes += String.fromCharCode(...value.subarray(i, i + 16384));
  return btoa(bytes);
}
// `Uint8Array.from` with a function takes 20 times as long.
function bytesOf(value) {
  const data = atob(value), bytes = new Uint8Array(data.length);
  for (let i = 0; i < data.length; i++) bytes[i] = data.charCodeAt(i);
  return bytes;
}
function decoded(type, value) {
  if (value == null) return value;
  switch (type.kind) {
    case "bytes": return bytesOf(value);
    case "option": return decoded(type.inner, value);
    case "list": return value.map(item => decoded(type.item, item));
    case "named": return Object.fromEntries(Object.entries(value).map(([name, field]) => [name, decoded(types[type.name][name], field)]));
  }
  return value;
}
const output = () => text.decode(new Uint8Array(core.memory.buffer, core.exact_output(), core.exact_output_length()));
function run(name, fields) {
  const operation = utf8.encode(name);
  const input = core.exact_input(operation.length + fields.length);
  const bytes = new Uint8Array(core.memory.buffer, input);
  bytes.set(operation);
  bytes.set(fields, operation.length);
  const answered = core.exact_call(operation.length);
  return answered ? {value: decoded(results[name], JSON.parse(output()))} : {error: output()};
}
onmessage = async ({data}) => {
  if (!core) {
    try {
      let bytes;
      [bytes, types, results] = data;
      core = (await WebAssembly.instantiate(bytes)).instance.exports;
      postMessage({});
    } catch (error) { postMessage({refused: String(error)}); }
    return;
  }
  let answer, fields;
  try { fields = utf8.encode(JSON.stringify(data[1], encoded)); }
  catch (error) { return postMessage({error: String(error)}); }
  // The text of a panic is in the module's memory. A stack or memory that ran out leaves none.
  try { answer = run(data[0], fields); } catch (error) { answer = {ended: output() || String(error)}; }
  postMessage(answer);
};

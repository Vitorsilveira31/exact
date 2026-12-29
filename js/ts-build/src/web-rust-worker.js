// Runs the app's Rust sources, one call at a time. The first message is the module.
let core, session;
function call(input) {
  const at = core.exact_logic_alloc(input.length) >>> 0;
  if (!at) throw new RangeError('no memory is left for a call');
  new Uint8Array(core.memory.buffer, at, input.length).set(input);
  const refused = core.exact_logic_call(session, at, input.length);
  core.exact_logic_dealloc(at, input.length);
  if (refused) throw new Error('it could not read a call');
  const start = core.exact_logic_output(session) >>> 0;
  return new Uint8Array(core.memory.buffer).slice(start, start + core.exact_logic_output_len(session));
}
onmessage = async ({data}) => {
  try {
    if (core) {
      const output = call(data);
      return postMessage({output}, [output.buffer]);
    }
    core = (await WebAssembly.instantiate(data)).instance.exports;
    session = core.exact_logic_create();
    postMessage({output: core.exact_logic_abi()});
  } catch (error) {
    // A panic leaves the memory in an unknown state, so the page ends the module.
    postMessage({ended: String(error.message ?? error)});
  }
};

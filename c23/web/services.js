// Use the packages' browser implementations, including their unavailable
// states, Contact Picker and iCalendar download. No address book or calendar
// database is exposed by these modules on the Web.
import { implementation as contacts } from '../../packages/contacts/web/index.js';
import { implementation as calendar } from '../../packages/calendar/web/index.js';

export function services(ex, memory, read, refresh) {
  const context = { agent: false, log() {} };
  const methods = new Map(Object.entries({ ...contacts(context), ...calendar(context) }));
  const active = [];
  const encoder = new TextEncoder();

  async function run(i, token) {
    let bytes;
    try {
      const invoke = methods.get(read(ex.ex_service_name(i)));
      // Start the native picker/download in the click's activation, before
      // yielding. Unsupported reads and writes have no result.
      const result = await invoke?.(JSON.parse(read(ex.ex_service_args(i))));
      if (result && !result.error) bytes = encoder.encode(JSON.stringify(result));
    } catch {
      // A denied or cancelled request leaves the mutation empty.
    }
    if (active[i] !== token || ex.ex_service_token(i) !== token) return;
    active[i] = 0;
    const length = bytes?.length < 65536 ? bytes.length : 0;
    const ptr = length ? ex.ex_response_buffer() : 0;
    if (length) {
      memory.set(bytes, ptr);
      memory[ptr + length] = 0;
    }
    if (ex.ex_service_reply(i, token, ptr, length)) refresh();
  }

  return () => {
    for (let i = 0; i < ex.ex_service_count(); ++i) {
      const token = ex.ex_service_token(i);
      if (active[i] === token) continue;
      active[i] = token;
      if (token > 0) run(i, token);
    }
  };
}

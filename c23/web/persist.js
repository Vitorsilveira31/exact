// Use the app and field keys of the standalone web publisher. The C
// decoder validates both new values and imports against the Contract.
export function persistence(ex, read, refresh) {
  const memory = new Uint8Array(ex.memory.buffer, ex.ex_persist_buffer(), 65536);
  const encoder = new TextEncoder();
  const settings = PERSIST_SETTINGS;
  const fields = Array.from({length: ex.ex_persist_count()}, (_, i) => {
    const slot = PERSIST_NAMED && settings[i];
    const initial = read(ex.ex_persist_json(i));
    return {i, slot, key:slot?.key ?? read(ex.ex_persist_key(i)), initial, saved:initial};
  });
  const storage = row => PERSIST_WINDOWS && row.slot?.tab ? globalThis.sessionStorage : globalThis.localStorage;
  const fits = PERSIST_NAMED && (text => text.length <= 16384 && encoder.encode(text).length <= 16384);
  function stage(row, text) {
    if (text === null || text.length >= memory.length || (PERSIST_NAMED && row.slot && !fits(text))) return false;
    const size = encoder.encodeInto(text, memory);
    return size.read === text.length && ex.ex_persist_load(row.i, memory.byteOffset, size.written);
  }

  const legacy = PERSIST_NAMED && ((row, area) => {
    if (stage(row, area.getItem(row.key + ':import'))) return true;
    if (PERSIST_IMPORTS) for (const [key, path] of row.slot.sources ?? []) {
      const raw = area.getItem(key);
      if (raw === null) continue;
      try {
        let item = JSON.parse(raw);
        for (const field of path) {
          if (item === null || typeof item !== 'object' || !Object.hasOwn(item, field)) {
            item = undefined;
            break;
          }
          item = item[field];
        }
        if (item !== undefined && stage(row, JSON.stringify(item))) {
          // A concurrent edit owns the primary key. Cache the import
          // separately only after the model accepts the whole batch.
          row.imported = true;
          return true;
        }
      } catch { /* Try the next declared source. */ }
    }
    return false;
  });

  function restore(event) {
    const staged = [];
    ex.ex_persist_begin();
    for (const row of fields) {
      if (event && ((PERSIST_WINDOWS && row.slot?.tab) || (event.key !== null && event.key !== row.key))) continue;
      try {
        const area = storage(row);
        if (event && event.storageArea !== area) continue;
        const raw = area.getItem(row.key);
        if (event) {
          // A newer write can overtake a storage event, including a clear.
          if (raw !== event.newValue) continue;
          const next = raw ?? row.initial;
          if (next.length >= memory.length || next === row.saved ||
              JSON.stringify(JSON.parse(next)) === JSON.stringify(JSON.parse(row.saved)))
            continue;
          if (!stage(row, next)) continue;
        } else if (raw === null) {
          if (!PERSIST_NAMED || !row.slot || !legacy(row, area)) continue;
        } else if (!stage(row, raw)) {
          throw Error("What was saved is too long or does not fit the state's type.");
        }
        staged.push(row);
      } catch (error) {
        if (!event) console.warn(row.key + ' was not read. ' + error);
      }
    }
    if (!ex.ex_persist_apply()) {
      console.warn('The saved settings were refused. Previous values were kept.');
      return;
    }
    for (const row of staged) {
      row.saved = read(ex.ex_persist_json(row.i));
      if (PERSIST_IMPORTS && !event && row.imported) {
        try { storage(row).setItem(row.key + ':import', row.saved); } catch { /* Storage can be read-only. */ }
      }
    }
    if (event && staged.length) refresh();
  }
  restore();
  if (PERSIST_ORIGIN) addEventListener('storage', restore);
  return () => {
    for (const row of fields) {
      const value = read(ex.ex_persist_json(row.i));
      if (value === row.saved) continue;
      try {
        if (!value || (PERSIST_NAMED && row.slot && !fits(value))) throw Error('The setting is too long.');
        storage(row).setItem(row.key, value);
        row.saved = value;
        row.lost = false;
      } catch (error) {
        if (!row.lost) console.warn(row.key + ' was not saved. The next start reads the last saved value. ' + error);
        row.lost = true;
      }
    }
  };
}

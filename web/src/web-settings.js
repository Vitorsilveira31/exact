// Rows hold the slot index, key and decoder. Named settings also carry imports and an optional window flag.
// A value that holds a record is kept beside the shape in the row's last element.
// Compare lists by content without serializing unchanged scalar drafts.
function persistSnapshot(value) {
  return Array.isArray(value) ? JSON.stringify(value) : value;
}
/*record{*/function persistText(row, value) {
  return JSON.stringify(row[5] ? [row[5], value] : value);
}
/*}else{*//*}record*//*settings{*/const SETTING_BYTES = 16384;
function fitsSetting(text) {
  return text.length <= SETTING_BYTES && new TextEncoder().encode(text).length <= SETTING_BYTES;
}/*}else{*//*}settings*/
function persistDecode(row, raw/*legacy{*/, path/*}else{*//*}legacy*/) {
  if (raw === null) return undefined;
  /*settings{*/if (/*legacy{*/!path && /*}else{*//*}legacy*/row[3] && !fitsSetting(raw)) return undefined;/*}else{*//*}settings*/
  try {
    let item = JSON.parse(raw);
    /*legacy{*/if (path) for (const field of path) {
      if (item === null || typeof item !== 'object' || !Object.hasOwn(item, field)) return undefined;
      item = item[field];
    }/*}else{*//*}legacy*/
    const result = row[2](item);
    /*legacy{*/if (path && result !== undefined && !fitsSetting(/*record{*/persistText(row, result)/*}else{*/JSON.stringify(result)/*}record*/)) return undefined;/*}else{*//*}legacy*/
    return result;
  } catch { return undefined; }
}
/*account{*/let persistPartition;
function persistOpen(name) {
  persistPartition = name;
  if (!name) return;
  for (const row of PERSIST_SLOTS) {
    row[1] = name + ':' + row.base;
    write(row[0], persistHydrate(row[0], row.initial));
  }
}
/*}else{*//*}account*/function persistHydrate(index, initial) {
  const row = PERSIST_SLOTS.find(r => r[0] === index);
  if (!row) return initial;
  /*account{*/if (!persistPartition) {
    row.initial = initial;
    row.base = row[1];
    return initial;
  }
  /*}else{*//*}account*//*origin{*/row.initial = initial;/*}else{*//*}origin*/
  const key = row[1];
  let value, why;
  try {
    const storage = /*window{*/row[4] ? globalThis.sessionStorage : /*}else{*//*}window*/globalThis.localStorage;
    const current = storage.getItem(key);
    value = persistDecode(row, current);
    if (current !== null && value === undefined) why = "What was saved is too long or does not fit the state's type.";
    /*settings{*/if (current === null && row[3]) {
      value = persistDecode(row, storage.getItem(key + ':import'));
      /*legacy{*/if (value === undefined/*forget{*/ && storage.getItem(key + ':import') !== ''/*}else{*//*}forget*/) {
        for (const [source, path] of row[3]) {
          value = persistDecode(row, storage.getItem(source), path);
          if (value === undefined) continue;
          // A choice made concurrently by another page always owns the primary key.
          try { storage.setItem(key + ':import', /*record{*/persistText(row, value)/*}else{*/JSON.stringify(value)/*}record*/); } catch {}
          break;
        }
      }/*}else{*//*}legacy*/
    }/*}else{*//*}settings*/
  } catch (error) { why = error; }
  if (why) console.warn(key + ' was not read, so the state starts from its declared value. ' + why);
  if (value === undefined) value = initial;
  row.saved = persistSnapshot(value);
  return value;
}
/*origin{*/function persistChange({storageArea, key, newValue}) {
  if (/*account{*/!persistPartition || /*}else{*//*}account*/hidden || !r.isConnected) return;
  const updates = [];
  try {
    if (storageArea !== globalThis.localStorage) return;
    for (const row of PERSIST_SLOTS) {
      /*window{*/if (row[4]) continue;/*}else{*//*}window*/
      if (key !== null && key !== row[1]) continue;
      // A newer write can overtake a queued change, even a clear.
      if (storageArea.getItem(row[1]) !== newValue) continue;
      const value = newValue === null ? row.initial : persistDecode(row, newValue);
      if (value === undefined) continue;
      const next = persistSnapshot(value);
      if (next !== row.saved) updates.push([row, value, next, row.saved]);
    }
  } catch { return; }
  if (!updates.length) return;
  // persistSave runs inside the turn. Stage its comparison value and undo it on refusal.
  const result = turn(() => {
    for (const [row, value, next] of updates) {
      row.saved = next;
      write(row[0], value);
    }
  });
  if (result !== 'Accepted') {
    for (const [row, , , previous] of updates) row.saved = previous;
  }
}
addEventListener('storage', persistChange);
/*}else{*//*}origin*/
/*forgets{*/// The initial value that the turn stores. Its key goes once the turn stands.
function persistForget(index, value) {
  browserCommands.push([persistRemove, index, persistSnapshot(value)]);
  return value;
}
function persistRemove(index, initial) {
  /*account{*/if (!persistPartition) return;
  /*}else{*//*}account*/const row = PERSIST_SLOTS.find(r => r[0] === index);
  // A later assignment chooses this value. Other removals may still be pending.
  if (persistSnapshot(read()[index]) !== initial) return persistSave([row]);
  const key = row[1];
  try {
    const storage = /*window{*/row[4] ? globalThis.sessionStorage : /*}else{*//*}window*/globalThis.localStorage;
    storage.removeItem(key);
    // The empty import keeps the next start from importing the older key again.
    /*settings{*/if (row[3]) /*legacy{*/if (row[3].length) storage.setItem(key + ':import', ''); else /*}else{*//*}legacy*/storage.removeItem(key + ':import');/*}else{*//*}settings*/
    // After a refused removal, the next accepted turn saves the initial value.
    row.saved = initial;
    row.lost = 0;
  } catch (why) {
    console.warn(key + ' was not forgotten. The next start reads the last saved value. ' + why);
  }
}
/*}else{*//*}forgets*/function persistSave(/*forget{*/rows/*}else{*//*}forget*/) {/*account{*/
  if (!persistPartition) return;/*}else{*//*}account*/
  const values = read();
  for (const row of /*forget{*/rows ?? /*}else{*//*}forget*/PERSIST_SLOTS) {
    const [index, key] = row;
    /*forget{*/if (browserCommands?.some(([run, slot]) => run === persistRemove && slot === index)) continue;
    /*}else{*//*}forget*/try {
      const value = values[index];
      const next = persistSnapshot(value);
      if (next === undefined || row.saved === next) continue;
      /*settings{*/const stable = row[3];/*}else{*//*}settings*/
      const limit = /*settings{*/stable ? SETTING_BYTES : /*}else{*//*}settings*/65536;
      const tooLong = 'Keep its JSON within ' + limit / 1024 + ' KiB.';
      // Even without escapes, JSON adds two quotes. UTF-8 needs at least one byte per code unit.
      if (typeof value === 'string' && value.length + 2 > limit) throw tooLong;
      const json = Array.isArray(value)/*record{*/ && !row[5]/*}else{*//*}record*/ ? next : /*record{*/persistText(row, value)/*}else{*/JSON.stringify(value)/*}record*/;
      if (/*settings{*/stable ? !fitsSetting(json) : /*}else{*//*}settings*/json.length > limit) throw tooLong;
      /*window{*/(row[4] ? globalThis.sessionStorage : globalThis.localStorage)/*}else{*/globalThis.localStorage/*}window*/.setItem(key, json);
      // A refused write must still be eligible on the next accepted turn.
      row.saved = next;
      row.lost = 0;
    } catch (why) {
      if (!row.lost) console.warn(key + ' was not saved. The next start reads the last saved value. ' + why);
      row.lost = 1;
    }
  }
}

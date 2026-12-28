// What the browser's own files cost, without a store.

// What taking a pool file back costs by its length: the truncate to nothing and the flush
// after it, the least and the median of three, in milliseconds.
export async function takeBacks() {
  const body = async ({data: bytes}) => {
    const root = await navigator.storage.getDirectory(), times = [];
    const file = await (await root.getFileHandle('take-back', {create: true})).createSyncAccessHandle();
    try {
      const piece = new Uint8Array(1 << 20).fill(165);
      for (let run = 0; run < 3; run++) {
        for (let at = 0; at < bytes; at += piece.length) file.write(piece, {at});
        file.flush();
        const start = performance.now();
        file.truncate(0);
        const truncated = performance.now();
        file.flush();
        times.push([performance.now() - start, truncated - start]);
      }
      times.sort((a, b) => a[0] - b[0]);
      postMessage({bytes, least: times[0][0], median: times[1][0], medianTruncate: times[1][1]});
    } catch (error) { postMessage({bytes, error: String(error)}); } finally {
      file.close();
      await root.removeEntry('take-back');
    }
  };
  const url = URL.createObjectURL(new Blob([`onmessage = ${body}`], {type: 'text/javascript'}));
  const rows = [];
  for (const mib of [1, 16, 200]) {
    const measuring = new Worker(url);
    rows.push(await new Promise((resolve, reject) => {
      measuring.onmessage = ({data}) => resolve(data);
      measuring.onerror = reject;
      measuring.postMessage(mib << 20);
    }));
    measuring.terminate();
  }
  return rows;
}

// A reading, not a check: the platform's read alone, 4 MiB taken a unit a call and a span
// a call through a synchronous handle, eight passes a timing.
export async function readAlone(bytes = 4 << 20) {
  const code = `onmessage = async ({data: bytes}) => {
    const root = await navigator.storage.getDirectory();
    const file = await (await root.getFileHandle('open-rate-read', {create: true})).createSyncAccessHandle();
    file.truncate(0);
    file.write(new Uint8Array(bytes).fill(7), {at: 0});
    file.flush();
    const time = size => {
      const buffer = new Uint8Array(size), times = [];
      for (let run = 0; run < 5; run++) {
        const start = performance.now();
        for (let pass = 0; pass < 8; pass++) for (let at = 0; at < bytes; at += size) file.read(buffer, {at});
        times.push((performance.now() - start) / 8);
      }
      return times.sort((a, b) => a - b)[2];
    };
    const result = {unitMs: time(4096), spanMs: time(262144)};
    file.close();
    await root.removeEntry('open-rate-read');
    postMessage(result);
  };`;
  const port = new Worker(URL.createObjectURL(new Blob([code], {type: 'text/javascript'})));
  try {
    return await new Promise((resolve, reject) => {
      port.onmessage = ({data}) => resolve(data);
      port.onerror = event => reject(Error(event.message));
      port.postMessage(bytes);
    });
  } finally { port.terminate(); }
}

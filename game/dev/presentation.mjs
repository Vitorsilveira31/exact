import { assetName, declaredAsset } from './place.mjs';

export function presentationPath(page) {
  if (page.presentation === undefined) return;
  const name = assetName(page.presentation);
  if (!declaredAsset(process.cwd(), name) || !name.endsWith('.mjs'))
    throw Error('invalid presentation in page.mjs; fix: name a loader module such as web/sheet.mjs');
  if (page.files?.map(assetName).includes('presentation.mjs') || page.check?.module?.split('/').pop() === 'presentation.mjs')
    throw Error('presentation.mjs is a build output; fix: choose a different name for the page file');
  return name;
}

export function presentationSource(source) {
  const { exports, imports } = new Bun.Transpiler({ loader: 'js' }).scan(source);
  if (!exports.includes('default') || imports.length)
    throw Error('invalid presentation module; fix: export a default loader with no imports');
  return source;
}

// The page may wait before opening. Observe an early rejection now and report
// it at startup. Drop the promise as soon as the worker claims the bytes.
function beginPresentation(load, base, signal) {
  let pending = Promise.resolve().then(() => load(base, signal));
  pending.catch(() => {});
  return async (wait, put, invoke) => {
    const arriving = pending;
    pending = null;
    const bytes = await wait(arriving);
    signal.throwIfAborted();
    if (!(bytes instanceof Uint8Array) || !bytes.length || bytes.length > 0x7fffffff)
      throw Error('invalid presentation payload; fix: return a nonempty Uint8Array smaller than 2 GiB');
    put(bytes);
    invoke('presentation');
  };
}

export function presentationWorker(source, previewPath) {
  const replace = (seam, code) => {
    if (source.split(seam).length !== 2) throw Error(`expected one ${seam}; fix: check the presentation loader in the worker`);
    source = source.replace(seam, () => code);
  };
  const start = `(${beginPresentation})(loadPresentation, new URL('${previewPath ? '../' : './'}', import.meta.url), lifetime.signal)`;
  if (previewPath) {
    const url = '/' + previewPath.split('/').map(encodeURIComponent).join('/');
    replace('const presentation = null;', `const lifetime = new AbortController();
const presentation = { lifetime, prepare: ${start} };`);
    return `import loadPresentation from ${JSON.stringify(url)};\n${source}`;
  }
  const compiled = 'compiled.catch(() => {});';
  const negotiated = 'wasm.set_capabilities?.(pointer, device.capabilities());';
  replace(compiled, `${compiled}\nconst preparePresentation = ${start};`);
  replace(negotiated, `${negotiated}\n      await preparePresentation(wait, put, invoke);`);
  return `import loadPresentation from './presentation.mjs';\n${source}`;
}

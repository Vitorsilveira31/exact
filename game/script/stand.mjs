// Puts the 3D stage in a page: the engine's renderer in a worker, or the CPU's picture where a browser has no WebGPU.
import { render, stockOf } from './raster.mjs';
import { shapeBytes } from './scene.mjs';

const unpack = async text => new Uint8Array(await new Response(new Blob([Uint8Array.from(atob(text), c => c.charCodeAt(0))]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer());
/** A URL holding its own bytes: the worker of a page opened from a disk can fetch no other. */
const held = (body, type) => new Promise((resolve, reject) => { const reader = new FileReader(); reader.onload = () => resolve(reader.result); reader.onerror = () => reject(reader.error); reader.readAsDataURL(new Blob([body], { type })); });

/** `show(scene, tall)` draws a scene and settles once another can be shown; `tall` widens the view of a window taller than the game. */
export async function stand(canvas, shapes, { open, worker, wasm, stock }) {
  const adapter = await navigator.gpu?.requestAdapter().catch(() => null);
  if (adapter) try {
    const [module, own, none] = await Promise.all([unpack(wasm).then(bytes => held(bytes, 'application/wasm')), held(shapeBytes(shapes), 'application/octet-stream'), held('{}', 'application/json')]);
    globalThis.exactStage = URL.createObjectURL(new Blob([worker.replace('exact:wasm', module).replace('exact:shapes', own).replaceAll('exact:refusals', none)], { type: 'text/javascript' }));
    const stage = await open(canvas, { held: true, onError: error => console.error(error), maxPixelRatio: 2 });
    let fallen;
    // A stage that fails leaves the game to the CPU's picture, once for all the pictures that waited on it.
    return { show: async (scene, tall) => {
      if (!fallen) try { return await stage.show(scene.bytes(tall)); } catch (error) { console.error(error); fallen ??= byHand(canvas, shapes, stock); }
      return (await fallen).show(scene, tall);
    } };
  } catch (error) { console.error(error); }
  return byHand(canvas, shapes, stock);
}

async function byHand(spent, shapes, stock) {
  const canvas = spent.cloneNode(), table = stockOf(await unpack(stock), shapes), pen = canvas.getContext('2d');
  spent.replaceWith(canvas);
  let height = 180;
  return { show: async (scene, tall) => {
    const box = canvas.getBoundingClientRect(), from = performance.now();
    canvas.height = height; canvas.width = Math.round(height * box.width / box.height);
    pen.putImageData(new ImageData(render(scene, table, canvas.width, canvas.height, tall).bytes, canvas.width), 0, 0);
    const took = performance.now() - from;
    height = Math.round(Math.max(90, Math.min(540, height * (took > 28 ? 0.9 : took < 16 ? 1.05 : 1))));
  } };
}

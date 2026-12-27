import assert from 'node:assert/strict';
import { crop, decodePng } from '../../scripts/png.mjs';
import { compare } from '../../scripts/parity.mjs';

export async function regions(page) {
  return page.evaluate(() => Array.from(document.querySelectorAll('canvas,[data-testid="cap-file"]'), el => {
    const { x, y, width, height } = el.getBoundingClientRect();
    return { id: el.closest('[data-testid]').dataset.testid, x, y, width, height };
  }));
}

// The original Web replayer converts curves to paths. Compare individual
// tiles with the project's Canvas Gallery bands (scripts/canvasparity.mjs),
// then require every pixel outside those tiles to match exactly.
export function compareGallery(actual, expected) {
  assert.deepEqual(actual.regions, expected.regions);
  const frames = [actual, expected].map(frame => decodePng(frame));
  for (const { id, x, y, width, height } of actual.regions) {
    const left = Math.max(0, Math.round(x)), top = Math.max(0, Math.round(y));
    const w = Math.min(frames[0].width, Math.round(x + width)) - left;
    const h = Math.min(frames[0].height, Math.round(y + height)) - top;
    if (w <= 0 || h <= 0) continue;
    const [a, b] = frames.map(frame => crop(frame, left, top, w, h));
    const { mean, off } = compare(a, b, 0, 0, { slop: 0, band: 32 });
    assert(mean <= 4 && off <= 0.06, id + ' mean ' + mean + ', fraction off ' + off);
    for (const frame of frames) for (let row = top; row < top + h; ++row) {
      const at = (row * frame.width + left) * 4;
      frame.data.fill(0, at, at + w * 4);
    }
  }
  assert(frames[0].data.every((value, i) => value === frames[1].data[i]), 'Canvas controls differ');
}

export async function canvasGallery(page, id, capture, variant) {
  const frame = async () => {
    await page.evaluate(async () => {
      await document.fonts.ready;
      await new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve)));
    });
    await capture();
  };
  const tap = name => id(name).click();
  for (const [j, sample] of ['fx-arc', 'fx-linear', 'fx-accumulate', 'fx-textalign', 'fx-image', 'cap-annotate'].entries()) {
    await tap('page-' + (j + 1));
    await id(sample).waitFor();
    await page.waitForFunction(name => {
      const el = document.querySelector('[data-testid="' + name + '"]');
      const c = el?.querySelector('canvas') || el;
      return c?.width > 0 && c.getContext('2d').getImageData(0, 0, c.width, c.height).data.some(x => x !== 0);
    }, sample);
    await frame();
    if (j === 1) {
      assert.deepEqual(await id('fx-bitmap').evaluate(el => {
        const c = el.querySelector('canvas') || el;
        return [c.width, c.height];
      }), [40, 25]);
      await tap('backdrop');
      await frame();
      await tap('backdrop');
    }
    if (j === 2) {
      for (let step = 1; step <= 3; ++step) {
        await tap('step');
        await page.waitForFunction(w => document.querySelector('[data-testid="fx-resize"]')?.clientWidth === w, 90 + 20 * step);
        await frame();
      }
    }
  }
  const save = async (button, width, mime, source = 'annotate') => {
    const previous = await id('cap-file').count() ? await id('cap-file').getAttribute('src') : '';
    await tap('capture-' + button);
    await id('captured').filter({ hasText: ' ' + width + 'x100 @1 image/' + mime }).waitFor();
    await page.waitForFunction(before => {
      const img = document.querySelector('[data-testid="cap-file"]');
      return img?.complete && img.naturalWidth && img.getAttribute('src') !== before;
    }, previous);
    await id('cap-file').evaluate(img => img.decode());
    assert.deepEqual(await id('cap-file').evaluate(img => [img.naturalWidth, img.naturalHeight]), [width, 100]);
    if (mime === 'png') assert(await id('cap-file').evaluate((img, name) => {
      const el = document.querySelector('[data-testid="cap-' + name + '"]');
      const src = el.querySelector('canvas') || el;
      const copy = document.createElement('canvas');
      copy.width = img.naturalWidth;
      copy.height = img.naturalHeight;
      copy.getContext('2d').drawImage(img, 0, 0);
      return copy.toDataURL() === src.toDataURL();
    }, source));
  };
  await save('annotate', 150, 'png');
  await frame();
  await save('blank', 150, 'png', 'blank');
  await save('jpeg', 150, 'jpeg');
  if (variant === 'c23') {
    for (const [button, expected] of [['missing', 'NotFoundError'], ['refused', 'NotAllowedError'],
        ['rust-refused', 'NotAllowedError']]) {
      await tap('capture-' + button);
      await id('captured').filter({ hasText: expected }).waitFor();
      assert.equal(await id('cap-file').count(), 0);
    }
    await save('turn', 150, 'png');
    await save('resize', 160, 'png');
    await save('rust', 170, 'png');
    await save('rust-jpeg', 170, 'jpeg');
  }
  await page.reload();
  await id('fx-arc').waitFor();
  await page.waitForFunction(() => {
    const c = document.querySelector('canvas');
    return c?.width && c.getContext('2d').getImageData(0, 0, c.width, c.height).data.some(x => x !== 0);
  });
  // Clicking the last toolbar control can scroll a narrow viewport a few
  // pixels. A reload may restore that position after the new first paint.
  await page.evaluate(() => {
    window.scrollTo(0, 0);
    for (const el of document.querySelectorAll('body, #exact-root, main')) el.scrollLeft = 0;
  });
}

import { PNG } from 'playwright-core/lib/utilsBundle';

// Chromium animates indeterminate progress outside the Web Animations
// API. Use the first frame with the segment at the left edge. Each page
// reaches this phase independently. Return the unmodified viewport PNG.
export async function atProgressStart(page, screenshot) {
  const bar = page.getByRole('progressbar',{name:'Loading reviews'});
  const box = await bar.boundingBox();
  const x = Math.round(box.x), y = Math.round(box.y + box.height/2);
  for (let attempt=0; attempt<400; attempt++) {
    const bytes = await screenshot();
    const image = PNG.sync.read(bytes);
    const pixel = (image.width*y+x)*4;
    const blue = offset => image.data[pixel+4*offset+2]-image.data[pixel+4*offset] > 100;
    if (blue(0) && blue(1)) return bytes;
  }
  throw Error('Indeterminate progress never reached the left edge');
}

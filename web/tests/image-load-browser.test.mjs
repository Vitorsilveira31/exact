import {expect} from 'bun:test';
import {publishedPages} from './support/published-pages.mjs';

const {published, holdScripts} = publishedPages();

const word = n => [n >> 8, n & 255];
const segment = (marker, ...bytes) => [255, marker, ...word(bytes.length + 2), ...bytes];
// A grey JPEG of 4032 by 3024 pixels. Its EXIF orientation 6 turns it upright by a quarter turn.
// Both Huffman tables hold the single code 0, so each block of 8 by 8 pixels is two zero bits.
const photo = Buffer.concat([Buffer.from([
  255, 0xd8,
  ...segment(0xe1, ...Buffer.from('Exif\0\0MM'), 0, 42, 0, 0, 0, 8, 0, 1, 1, 0x12, 0, 3, 0, 0, 0, 1, 0, 6, 0, 0, 0, 0, 0, 0),
  ...segment(0xdb, 0, ...Array(64).fill(1)),
  ...segment(0xc0, 8, ...word(3024), ...word(4032), 1, 1, 0x11, 0),
  ...[0x00, 0x10].flatMap(table => segment(0xc4, table, 1, ...Array(15).fill(0), 0)),
  ...segment(0xda, 1, 1, 0, 0, 63, 0),
]), Buffer.alloc(4032 * 3024 / 64 / 4), Buffer.from([255, 0xd9])]);
const plain = '<svg xmlns="http://www.w3.org/2000/svg"><rect width="9" height="9"/></svg>';
const sized = plain.replace('<svg', '<svg width="40" height="20"');

const app = `component App:
  state source = "assets/photo.jpg"
  state told = ""
  state count = 0
  action loaded(e: ImageLoadEvent):
    told = \`\${told}\${e.naturalWidth}x\${e.naturalHeight} \`
  action counted:
    count = count + 1
  action change(to: string):
    source = to
  view:
    column align-items="start":
      image source alt="Photo" width=100 load=loaded testId="photo"
      image "assets/photo.jpg" alt="Counted" width=100 load=counted
      button "Plain" press=change("assets/plain.svg")
      button "Sized" press=change("assets/sized.svg")
      text told testId="told"
      text \`\${count}\` testId="count"
`;

published('a load tells the size of the file of each source, once', 'image-load', app, '/', async (page, mode) => {
  const told = async text => {
    await page.waitForFunction(text => document.querySelector('[data-testid=told]').textContent.trim() === text, text)
      .catch(async () => expect(await page.getByTestId('told').textContent(), mode).toBe(text));
    // An action that ran twice would add to the text by the next frame.
    await page.evaluate(() => new Promise(done => requestAnimationFrame(() => requestAnimationFrame(done))));
    expect((await page.getByTestId('told').textContent()).trim(), mode).toBe(text);
    expect(await page.getByTestId('count').textContent(), mode).toBe('1');
  };
  await told('3024x4032');
  expect((await page.getByTestId('photo').boundingBox()).width).toBe(100);

  // The browser has both images before the page starts, so no listener of the app heard them load.
  const start = holdScripts();
  try {
    await page.reload({waitUntil: 'commit'});
    await page.waitForFunction(() => {
      const images = [...document.images];
      return images.length === 2 && images.every(image => image.complete && image.naturalWidth === 3024);
    });
    expect(await page.getByTestId('told').textContent(), mode).toBe('');
  } finally {
    start();
  }
  await told('3024x4032');
  await page.getByRole('button', {name: 'Plain'}).click();
  await told('3024x4032 300x150');
  await page.getByRole('button', {name: 'Sized'}).click();
  await told('3024x4032 300x150 40x20');
}, [], {'assets/photo.jpg': photo, 'assets/plain.svg': plain, 'assets/sized.svg': sized});

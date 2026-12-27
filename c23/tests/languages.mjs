// Exercise the original texts fixture and semantics catalogs through the
// real Web bootstrap. Every document and translation is served locally.
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { chromium } from 'playwright-core';

function build(app) {
  execFileSync('make', ['web', 'APP=' + app]);
  return readFileSync('build/web/index.html');
}
const browser = await chromium.launch({executablePath: process.env.CHROMIUM_PATH});
async function open(body, locale, language, check) {
  const page = await browser.newPage({locale});
  const errors = [];
  page.setDefaultTimeout(8000);
  page.on('pageerror', error => errors.push(error));
  const url = 'https://catalogs.invalid/';
  await page.route('**/*', route => route.request().url() === url
    ? route.fulfill({contentType: 'text/html', body}) : route.abort());
  const text = async (id, expected) =>
    assert.equal(await page.getByTestId(id).textContent(), expected, locale + ' ' + id);
  try {
    await page.goto(url);
    await check(page, text);
    assert.equal(await page.locator('html').getAttribute('lang'), language);
    assert.deepEqual(errors, []);
  } finally {
    await page.close();
  }
}
try {
  const fixture = build('../apps/web-fixture/texts/app.contract');
  for (const [locale, language, noun, button] of [
    ['en-US', 'en', 'items', 'Add'],
    ['de-DE', 'de', 'Dinge', 'Mehr'],
    ['de-AT', 'de-AT', 'Sachen', 'Add'],
    ['pt-BR', 'en', 'items', 'Add'],
  ]) {
    await open(fixture, locale, language, async (page, text) => {
      await text('label', '1 ' + noun);
      await text('run', button);
      await page.getByTestId('run').click();
      await text('label', '2 ' + noun);
      await text('run', button);
    });
  }
  const messages = build('../semantics/corpus/localized/texts.contract');
  await open(messages, 'fr-CA', 'fr', async (page, text) => {
    await text('first', 'Sans paramètres');
    await text('greeting', 'Bonjour, Ada !');
    await text('escaped', 'Braces {kept} and a backslash \\ stay');
    await page.getByTestId('name').fill('Grace {x}');
    await page.getByTestId('more').click();
    await text('unicode', '日本 Grace {x} 😀');
    await text('log', 'Value: 3 end');
    await text('count', '7.5 items, 7.5 again; done=true');
  });
  const formats = build('../semantics/corpus/localized-formats/formats.contract');
  await open(formats, 'en-US', 'de', async (page, text) => {
    await text('title', 'Formate');
    await text('labels', 'Dezember Dez So');
    await text('decimal', '1.234,5 -0,005 999.999 1.000.000.000.000');
    await page.getByTestId('grow').click();
    await text('labels', 'Dezember Dez Sa');
  });
  await open(formats, 'fr-FR', 'fr', async (page, text) => {
    await text('title', 'Formats');
    await text('decimal', '1 234,5 -0,005 999 999 1 000 000 000 000');
  });
  const austria = build('../semantics/corpus/localized-formats-at/formats.contract');
  await open(austria, 'en-US', 'de-AT-u-nu-latn', async (page, text) => {
    await text('numbers', '1 234,5 | € 1.234,50 | -$ 1.234,50 | 1 235 % | 1234');
    await page.getByTestId('grow').click();
    await text('numbers', '1 234 500 | € 1.234.500,00 | -$ 1.234.500,00 | 1 234 500 % | 1,2 Mio.');
  });
  console.log('Web catalogs and localized formats passed');
} finally {
  await browser.close();
}

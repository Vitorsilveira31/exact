// Run from c23/. Chromium sees only the files of each build, at the same origin.
import { chromium } from 'playwright-core';
import { execFileSync } from 'node:child_process';
import { resolve, sep } from 'node:path';
import { mkdirSync, writeFileSync } from 'node:fs';
import assert from 'node:assert/strict';

const reference = process.env.EXACT_REFERENCE;
const samples = [
  ['hello', 'apps/hello/app.contract'],
  ['counter', 'semantics/corpus/counter.contract'],
  ['inputs', 'semantics/corpus/actions/input-change.contract'],
  ['visibility', 'semantics/corpus/views/when-else.contract'],
  ['material', 'apps/material-specimens/app.contract'],
  ['disabled', 'apps/material-specimens/specimens/text-field-disabled.contract'],
  ['filled', 'apps/material-specimens/specimens/filled-button.contract'],
  ['checked', 'apps/material-specimens/specimens/checkbox-checked.contract'],
];
const browser = await chromium.launch({ executablePath: process.env.CHROMIUM_PATH });
let failures = 0;

async function exercise(dir, sample, width, scheme, variant) {
  const page = await browser.newPage({ viewport: { width, height: 720 }, colorScheme: scheme });
  page.setDefaultTimeout(10000);
  const errors = [];
  page.on('pageerror', e => errors.push(e.message));
  await page.route('**/*', route => {
    const url = new URL(route.request().url());
    const path = resolve(dir, '.' + (url.pathname === '/' ? '/index.html' : url.pathname));
    if (url.origin !== 'https://exact.test' || !path.startsWith(resolve(dir) + sep)) return route.abort();
    return route.fulfill({ path });
  });
  const id = name => page.getByTestId(name);
  const frames = [];
  async function capture() {
    await page.mouse.move(width - 1, 710);
    const frame = await page.screenshot({ animations: 'disabled', caret: 'hide' });
    const folder = 'build/screens/' + sample + '/' + width + '-' + scheme;
    mkdirSync(folder, { recursive: true });
    writeFileSync(folder + '/' + variant + '-' + frames.length + '.png', frame);
    frames.push(frame);
  }
  try {
    await page.goto('https://exact.test/');
    await page.waitForSelector('#exact-root > *');
    if (sample === 'hello') {
      assert.equal(await page.locator('#exact-root').innerText(), 'Hello world');
    } else if (sample === 'counter') {
      assert.equal(await id('msg').innerText(), 'hi: 0 (0)');
      await capture();
      await id('inc').click();
      await id('add').click();
      assert.equal(await id('msg').innerText(), 'hi!: 7 (14)');
    } else if (sample === 'inputs') {
      await id('first').fill('João');
      await id('last').fill('李 😀');
      assert.equal(await id('full').innerText(), 'João 李 😀');
      await id('last').fill('x'.repeat(1024));
      assert.equal(await id('last').inputValue(), '李 😀');
      await id('first').fill('<img>');
      assert.equal(await page.locator('img').count(), 0);
    } else if (sample === 'visibility') {
      assert.equal(await id('reset').isVisible(), false);
      await id('inc').click();
      await id('reset').click();
      assert(await id('zero').isVisible());
    } else if (sample === 'material') {
      assert.equal(await page.locator('#exact-root').innerText(), "Launch with x_plan naming a specimen's plan.");
    } else if (sample === 'disabled') {
      assert(await id('specimen').isDisabled());
      assert.equal(await id('specimen').inputValue(), 'Moby-Dick');
      assert.equal((await id('specimen').boundingBox()).width, 280);
    } else if (sample === 'filled') {
      assert.equal(await id('label').innerText(), 'Save');
      assert.equal(await id('specimen').getAttribute('data-button-style'), 'filled');
    } else if (sample === 'checked') {
      assert(await page.getByRole('checkbox', { name: 'Done' }).isChecked());
    }
    await capture();
    assert.deepEqual(errors, []);
    return frames;
  } finally {
    await page.close();
  }
}

try {
  for (const [sample, path] of samples) {
    try {
      execFileSync('make', ['web', 'APP=../' + path], { stdio: 'inherit' });
      for (const [width, scheme] of [[390, 'light'], [1024, 'dark']]) {
        const actual = await exercise('build/web', sample, width, scheme, 'c23');
        if (reference && ['hello', 'counter'].includes(sample)) {
          const expected = await exercise(resolve(reference, sample), sample, width, scheme, 'reference');
          assert.equal(expected.length, actual.length);
          for (let i = 0; i < actual.length; ++i) {
            assert(actual[i].equals(expected[i]), 'Screenshot differs at ' + sample + '/' + width + '-' + scheme + ' frame ' + i);
          }
          console.log('Identical frames', sample, width, scheme, actual.length);
        }
      }
      console.log('PASS', path);
    } catch (error) {
      ++failures;
      console.error('FAIL', path, error);
    }
  }
} finally {
  await browser.close();
}
if (failures) process.exitCode = 1;

import assert from 'node:assert/strict';
import { readdirSync, readFileSync, statSync } from 'node:fs';
import { join } from 'node:path';
import { suiteBrowser } from '../../tools/browser/launch.mjs';

function files(out) {
  const paths = readdirSync(out, {recursive: true}).filter(p => statSync(join(out, p)).isFile());
  return paths.map(p => p.replaceAll('\\', '/')).sort().map(p => [p, readFileSync(join(out, p), 'utf8')]);
}

function literal(field) {
  return '"' + field.split('').map(c => '\\u' + c.charCodeAt(0).toString(16).padStart(4, '0')).join('') + '"';
}

// A deferred script's filename is the hash of its contents, so its place in the list changes with the field.
function byRole(site) {
  const texts = new Map();
  for (const [path, text] of site) {
    const role = path.replace(/^regions\/[^/]+\.js$/, 'regions/script.js');
    texts.set(role, (texts.get(role) ?? '') + text);
  }
  return [...texts];
}

function checkFields(site, baseline, field) {
  const count = (s, needle) => s.split(needle).length - 1;
  assert.equal(site.length, baseline.length);
  site = byRole(site);
  baseline = byRole(baseline);
  let tables = 0;
  for (const [i, [path, text]] of site.entries()) {
    const [name, plain] = baseline[i];
    assert.equal(path, name);
    // HTML already contains closing script tags. Runtime hooks can also occur in their own right.
    const expected = count(text, 'const refusalFields=');
    const check = sample => {
      assert.equal(count(sample, field), count(plain, field), path + ' ' + field);
      assert.equal(count(sample, literal(field)), expected, path + ' ' + field);
    };
    check(text);
    if (field === 'error' && expected) {
      assert.throws(() => check(text.replace(literal(field), '"error"')), assert.AssertionError);
    }
    tables += expected;
  }
  assert(tables > 0);
}

function refusal(field) {
  if (!field.startsWith('/')) return {[field || 'reason']: 'x'};
  return field.slice(1).split('/').reduceRight((value, key) => ({[key]: value}), 'x');
}

const {browser} = await suiteBrowser();
async function observe(out, field) {
  const page = await browser.newPage();
  const errors = [], requests = [];
  page.on('pageerror', e => errors.push(e.message));
  await page.route('https://app.example/**', route => {
    const path = new URL(route.request().url()).pathname;
    return route.fulfill({path: join(out, path === '/' ? 'index.html' : path)});
  });
  await page.route('https://delivery.example/**', route => {
    requests.push([route.request().method(), route.request().url()]);
    return route.fulfill({status: 404, headers: {'Access-Control-Allow-Origin': '*'}, json: refusal(field)});
  });
  await page.goto('https://app.example/');
  await page.waitForFunction(() => document.querySelector('[data-testid=why]')?.innerText === 'x|x');
  assert.deepEqual(errors, []);
  assert.deepEqual(requests, [['GET', 'https://delivery.example/inventory']]);
  await page.context().close();
}

try {
  let baseline;
  for (const {build, out, field} of JSON.parse(readFileSync(process.argv[2]))) {
    const site = files(out);
    if (!field) {
      baseline = site;
      // A page whose sources declare no field carries no code for one.
      for (const [name, text] of site) assert(!text.includes('refusalFields'), `${build} ${name}`);
    } else {
      checkFields(site, baseline, field);
    }
    await observe(out, field);
    console.log(build, JSON.stringify(field), site.length, '1 GET, x|x');
  }
} finally {
  await browser.close();
}

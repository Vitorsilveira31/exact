import { expect, test } from 'bun:test';
import { readFileSync } from 'node:fs';
import { withBrowserApp } from './support/browser.mjs';

test('signing out fences pending file reads and upload responses', async () => {
  await withBrowserApp('upload-login', async (_, browser) => {
    const page = await browser.newPage();
    const source = name => readFileSync('js/ts-build/src/web-' + name + '.mjs', 'utf8');
    const modules = {
      '/__exact_storage.mjs': source('storage').replace('__EXACT_DATABASE_NAME__', '"test"'),
      '/__exact_http.mjs': source('http').replace('__EXACT_UPLOAD_GRANTS__',
        JSON.stringify({origins: ['self'], prefixes: ['app:/data']})),
      '/rust.mjs': source('rust').replace('__EXACT_RUST_SOURCES__', '{"read": [[], 0]}')
        .replace('__EXACT_RUST_INTEGRITY__', '""').replace('__EXACT_RUST_WORKER__', '""'),
    };
    await page.route('https://app.test/**', route => {
      const body = modules[new URL(route.request().url()).pathname];
      return route.fulfill(body ? {body, contentType: 'text/javascript'} : {body: '', contentType: 'text/html'});
    });
    await page.goto('https://app.test/');
    const results = await page.evaluate(async () => {
      const {fs} = (await import('/__exact_storage.mjs'))['import.meta.storage'];
      const {fetch: upload} = await import('/__exact_http.mjs');
      const path = 'app:/data/clip';
      const options = {method: 'PUT', exactBodyFrom: path};
      const outcome = promise => promise.then(() => 'resolved', error => String(error));
      const login = () => {
        const controller = new AbortController();
        globalThis.__exactLogin = {signal: controller.signal, files: () => 'test'};
        return () => controller.abort('signed out');
      };
      const signOut = login();
      await fs.writeFile(path, new Blob(['abc']));
      const read = Blob.prototype.arrayBuffer;
      Blob.prototype.arrayBuffer = function () {
        const pending = read.call(this);
        signOut();
        return pending;
      };
      const bytes = await outcome(fs.readFile(path));
      Blob.prototype.arrayBuffer = read;
      const leave = login();
      const reversed = await outcome(upload('/', {method: 'PUT',
        exactBodyFrom: {path: 'app:/data/missing', start: 5, end: 2}}));
      const omitted = await outcome(upload('/'));
      let sends = 0;
      globalThis.fetch = async () => {
        sends++;
        return {url: 'https://other.test/sink'};
      };
      const first = await outcome(upload('https://other.test/', options));
      const redirected = await outcome(upload('/', options));
      globalThis.fetch = () => {
        const pending = Promise.resolve({url: location.href});
        leave();
        return pending;
      };
      const response = await outcome(upload('/', options));
      return {bytes, response, reversed, omitted, first, redirected, sends};
    });
    expect(results).toEqual({
      bytes: 'signed out', response: 'signed out',
      reversed: 'RangeError: exactBodyFrom: start 5 is after end 2',
      omitted: 'TypeError: GET cannot send exactBodyFrom',
      first: 'TypeError: Grant net.fetch for https://other.test',
      redirected: 'TypeError: Grant net.fetch for https://other.test', sends: 1,
    });

    const rust = await page.evaluate(async () => {
      const login = new AbortController();
      globalThis.__exactLogin = {signal: login.signal};
      let loads = 0;
      globalThis.fetch = async () => {
        loads++;
        return {ok: true, async arrayBuffer() { login.abort('signed out'); }};
      };
      const {run} = await import('/rust.mjs');
      const read = () => run('read', []).catch(String);
      return [...await Promise.all([read(), read()]), await read(), loads];
    });
    expect(rust).toEqual(['signed out', 'signed out', 'signed out', 1]);
  });
});

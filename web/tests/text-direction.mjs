import {expect, test} from 'bun:test';
import {mkdirSync, readFileSync, writeFileSync} from 'node:fs';
import {join} from 'node:path';

export function directionTests(fixture, build, publish, localized, greetings, spoken, shows, picker, texts, context) {
test('a language picker changes direction with the selected table and reset', async () => {
  const app = localized('directions', { lang: 'fr' }, `component App:
  resource clock = exactTime()
  action arabic:
    setLocale("ar-EG")
  action system:
    setLocale("")
  view:
    column:
      text t("hi") testId="hi"
      text clock.resolvedLocale testId="locale"
      button "Arabic" press=arabic
      button "System" press=system
`, greetings);
  const server = publish(app, 'directions-site');
  const page = await context().browser.newPage({ locale: 'en' });
  try {
    await page.goto(server.url.href);
    expect(await spoken(page)).toEqual({ hi: 'Hello', lang: 'en', direction: 'ltr', document: ['en', ''] });
    for (const [button, hi, lang, direction] of [
      ['Arabic', 'مرحبا', 'ar', 'rtl'], ['System', 'Hello', 'en', 'ltr'],
    ]) {
      await page.getByText(button, { exact: true }).click();
      await shows(page, hi);
      expect(await page.getByTestId('locale').textContent()).toBe(lang);
      expect(await spoken(page)).toEqual({ hi, lang, direction, document: [lang, direction] });
    }
  } finally {
    await page.context().close();
    server.stop(true);
  }
}, 60000);

test('a calendar retries a refused language after the next accepted action', async () => {
  await picker('calendar-retry', `component App:
  state allowed = false
  derive month = formatDate("2026-12-24", 0, "month")
  derive value = 10 / ((month == "Dezember" && !allowed) ? 0 : 1)
  action change:
    setLocale("de")
  action allow:
    allowed = true
  view:
    column:
      text month testId="month"
      text value.toString()
      button "Switch" press=change
      button "Allow" press=allow
`, async (page, url, requests) => {
    await page.goto(url.href);
    await page.getByText('Switch').click();
    expect(await texts(page)).toEqual(['December']);
    expect(await page.locator('html').getAttribute('lang')).toBe('en');
    await page.getByText('Allow').click();
    expect(await texts(page)).toEqual(['Dezember']);
    expect(await page.locator('html').getAttribute('lang')).toBe('de');
    expect(requests).toEqual([]);
  });
}, 60000);

test('the inspector reports the default writing mode without an authored declaration', async () => {
  const server = publish(fixture, 'default-mode', ['--dev']);
  const page = await context().browser.newPage();
  try {
    await page.goto(server.url.href);
    expect(await page.evaluate(() => {
      const host = document.body.sessionHost;
      return [host.style('run', 'writing_mode'), host.styleTrace('run', 'writing_mode')[0].value];
    })).toEqual(['horizontal-tb', 'horizontal-tb']);
  } finally {
    await page.context().close();
    server.stop(true);
  }
});

test('vertical Japanese text keeps reading order across columns', async () => {
  const app = join(context().work, 'preview');
  mkdirSync(app);
  writeFileSync(join(app, 'app.json'), '{"name":"Preview","app":{"name":"Preview","id":"example.preview"}}');
  const sample = '「今日は、ABCを読む。」';
  writeFileSync(join(app, 'app.contract'), `component App:
  state vertical = true
  state big = false
  action grow:
    big = !big
  action turn:
    vertical = !vertical
  view:
    column width=300:
      text "${sample}" lang="ja" height=130 font-size=20 writing-mode=(vertical ? "vertical-rl" : "horizontal-tb") testId="sample"
      text align-self="flex-start" height=130 lang="ja" writing-mode=(vertical ? "vertical-rl" : "horizontal-tb") font-size=(big ? 24 : 16) testId="fit":
        text "「今日は、"
        strong "ABC"
        text "を読む。」"
      text (big ? "${sample}" : "本") writing-mode="vertical-rl" width=96 height=130 flex-shrink=0 overflow="hidden" testId="fixed"
      button "Font size" press=grow
      button "Turn" press=turn
`);
  const server = publish(app, 'vertical');
  const page = await context().browser.newPage();
  try {
    await page.goto(server.url.href);
    const block = page.getByTestId('sample');
    expect(await block.evaluate(element => {
      const selection = getSelection();
      selection.selectAllChildren(element);
      const columns = selection.getRangeAt(0).getClientRects();
      const {width, height} = element.getBoundingClientRect();
      return [width, height, columns[1]?.left < columns[0].left, selection.toString()];
    })).toEqual([300, 130, true, sample]);
    const fit = page.getByTestId('fit');
    const mode = () => fit.locator('strong').evaluate(el => getComputedStyle(el).writingMode);
    expect(await mode()).toBe('vertical-rl');
    const before = await fit.boundingBox();
    await page.getByText('Font size').click();
    expect((await fit.boundingBox()).width).toBeGreaterThan(before.width);
    const fixed = page.getByTestId('fixed');
    expect(await fixed.textContent()).toBe(sample);
    expect(await fixed.boundingBox()).toMatchObject({width: 96, height: 130});
    await page.getByText('Turn').click();
    expect(await mode()).toBe('horizontal-tb');
    expect(await block.evaluate(el => getComputedStyle(el).writingMode)).toBe('horizontal-tb');
  } finally {
    await page.context().close();
    server.stop(true);
  }
});

test('vertical text matches the core fixture at one em per character', async () => {
  const cases = JSON.parse(readFileSync(join(import.meta.dir, '../../engine/core-engine/tests/fixtures/writing-mode.json')));
  const app = join(context().work, 'columns');
  mkdirSync(app);
  writeFileSync(join(app, 'app.json'), '{"name":"Preview","app":{"name":"Preview","id":"example.preview"}}');
  const blocks = cases.map(([parent, attrs, count], i) => `      ${parent} width=300:
        text "${'X'.repeat(count)}" writing-mode="vertical-rl" font-size=20 line-height="24px" ${attrs} testId="sample${i}"`);
  writeFileSync(join(app, 'app.contract'), 'component App:\n  view:\n    column:\n' + blocks.join('\n') + '\n');
  const site = build(app, 'sizes');
  const page = await context().browser.newPage({viewport: {width: 320, height: 640}});
  try {
    await page.setContent(readFileSync(join(site, 'index.html'), 'utf8'));
    await page.addStyleTag({content: '[data-testid] {font-family:monospace;letter-spacing:calc(1em - 1ch);word-break:break-all}'});
    const boxes = await page.locator('[data-testid]').evaluateAll(nodes => nodes.map(node => {
      const {width, height, top} = node.getBoundingClientRect();
      return [width, height, top - node.parentElement.getBoundingClientRect().top];
    }));
    expect(boxes).toEqual(cases.map(row => row[3]));
  } finally {
    await page.context().close();
  }
});
}

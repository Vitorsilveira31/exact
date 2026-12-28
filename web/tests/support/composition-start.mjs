import {expect, test} from 'bun:test';

/** `compositionstart` with an input method that Chromium runs itself. */
export function registerCompositionStart({compose, drive, engineBrowser, field, mode, publish, text}) {
  const source = (tag, attributes = '') => `component App:
  state draft = ""
  state heard = ""
  state busy = false
  action begin(value: string, e: CompositionEvent):
    busy = true
    heard = heard + "[start " + value + "|" + e.data + "]"
  action edit(value: string, e: InputEvent):
    draft = value
    heard = heard + "[" + value + (e.isComposing ? "*" : "") + "]"
  action finish(value: string, e: CompositionEvent):
    busy = false
    heard = heard + "[end " + value + "|" + e.data + "]"
  view:
    column:
      ${tag} value=draft input=edit compositionstart=begin compositionend=finish${attributes} aria-label="Draft" testId="field"
      button "Other" testId="other"
      text heard testId="heard"
      text (busy ? "busy" : "idle") testId="busy"
`;
  const heard = async (publication, run, ...options) => {
    let result;
    await drive(engineBrowser('chromium'), publication, async page => { result = await run(page); }, ...options);
    return result;
  };
  const compositionEvent = (target, type, data) => target.evaluate((n, [type, data]) =>
    n.dispatchEvent(new CompositionEvent(type, {bubbles:true, data})), [type, data]);
  const read = async page => [await text(page, 'heard'), await text(page, 'busy'), await field(page).inputValue()];

  for (const tag of ['input', 'textarea']) test(`4 ${mode} ${tag} compositionstart runs once before the first composing input`, async () => {
    const run = async page => {
      const cdp = await page.context().newCDPSession(page);
      await field(page).focus();
      await compose(cdp, 'か');
      await compose(cdp, 'かな');
      expect(await text(page, 'busy')).toBe('busy');
      await cdp.send('Input.insertText', {text:'仮名'});
      await field(page).selectText();
      await compose(cdp, 'x');
      await compose(cdp, '');
      return read(page);
    };
    const publication = publish('start-' + tag, mode, source(tag));
    const expected = ['[start |][か*][かな*][仮名*][end 仮名|仮名][start 仮名|仮名][x*][*][end |]', 'idle', ''];
    expect(await heard(publication, run)).toEqual(expected);
    // A start with each edit of a composition fails the same check.
    const repeated = await heard(publication, run, html =>
      html.replaceAll("addEventListener('compositionstart',e=>begin", "addEventListener('beforeinput',e=>e.isComposing&&begin"));
    expect(repeated).not.toEqual(expected);
  });

  test(`4 ${mode} compositionstart is followed by an end when the field is left`, async () => {
    const run = (leave, attributes) => heard(publish('start-' + leave, mode, source('input', attributes)), async page => {
      const cdp = await page.context().newCDPSession(page);
      await field(page).focus();
      await compose(cdp, 'か');
      if (leave === 'focus') await page.getByTestId('other').focus();
      else await page.waitForTimeout(100);
      return read(page);
    });
    expect((await run('focus'))[1]).toBe('idle');
    expect(await run('disabled', ' disabled=busy')).toEqual(['[start |][end |]', 'idle', '']);
    expect(await run('readonly', ' readonly=busy')).toEqual(['[start |][*][end |]', 'idle', '']);
    // A browser can keep the composition of a disabled field without an event.
    expect(await heard(publish('start-disabled', mode, source('input', ' disabled=busy')), async page => {
      await compositionEvent(field(page), 'compositionstart', '');
      await page.waitForTimeout(100);
      return read(page);
    })).toEqual(['[start |][end |]', 'idle', '']);
  });

  test(`4 ${mode} compositionstart on one field changes nothing for another`, async () => {
    // B hears only the end, with and without a field that hears the start.
    const pair = (first, attributes = '') => `component App:
  state draft = ""
  state heard = ""
  state locked = false
  action lock:
    locked = true
  action begin(value: string):
    heard = heard + "[start " + value + "]"
  action finish(value: string, e: CompositionEvent):
    heard = heard + "[end " + value + "|" + e.data + "]"
  view:
    column:
${first}      input value=draft compositionend=finish${attributes} aria-label="Draft" testId="field"
      button "Lock" press=lock testId="lock"
      text heard testId="heard"
`;
    const start = '      input compositionstart=begin aria-label="First" testId="first"\n';
    const both = start.replace('=begin', '=begin compositionend=finish');
    const word = page => field(page).evaluate(n => {
      const event = (type, data) => n.dispatchEvent(new CompositionEvent(type, {bubbles:true, data}));
      event('compositionstart', '');
      n.value = 'か';
      event('compositionend', 'か');
    });
    // One handler for each field.
    expect(await heard(publish('start-apart', mode, pair(start)), async page => {
      await compositionEvent(page.getByTestId('first'), 'compositionstart', '');
      await word(page);
      return text(page, 'heard');
    })).toBe('[start ][end か|か]');
    const lose = async page => {
      await field(page).focus();
      await compositionEvent(field(page), 'compositionstart', '');
      await field(page).dispatchEvent('focusout');
      await compositionEvent(field(page), 'compositionstart', '');
      await page.getByTestId('lock').evaluate(n => n.click());
      await compositionEvent(field(page), 'compositionend', 'か');
      return text(page, 'heard');
    };
    for (const [name, first] of [['alone', ''], ['beside', both]])
      expect(await heard(publish('end-' + name, mode, pair(first, ' disabled=locked')), lose), name).toBe('');
  });

  test(`4 ${mode} a composition that is open when the page gets ready has its start first`, async () => {
    // Compose as soon as the parser adds the field, before the page's module runs.
    const early = page => page.addInitScript(() => {
      new MutationObserver((_, observer) => {
        const n = document.querySelector('[data-testid=field]');
        if (!n) return;
        observer.disconnect();
        n.dispatchEvent(new CompositionEvent('compositionstart', {bubbles:true, data:''}));
        n.value = 'か';
        n.dispatchEvent(new InputEvent('input', {bubbles:true, data:'か', isComposing:true}));
      }).observe(document, {childList:true, subtree:true});
    });
    // Beside a button, a field without a value has no other early input to keep.
    const unbound = source('input').replace(' value=draft input=edit', '').replace('"Other"', '"Other" press=clear')
      .replace('  action begin', '  action clear:\n    heard = ""\n  action begin');
    expect(await heard(publish('start-unbound', mode, unbound), page => text(page, 'heard'), null, early)).toBe('[start |]');
    await drive(engineBrowser('chromium'), publish('start-input', mode, source('input')), async page => {
      expect(await text(page, 'heard')).toBe('[start |][か*]');
      await page.evaluate(() => {
        const n = document.querySelector('[data-testid=field]');
        n.dispatchEvent(new CompositionEvent('compositionend', {bubbles:true, data:'か'}));
      });
      expect(await read(page)).toEqual(['[start |][か*][end か|か]', 'idle', 'か']);
    }, null, early);
  });
}

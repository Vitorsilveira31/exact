import {expect, test} from 'bun:test';

/** `writingsuggestions` as the browser reads it, from a literal, from state and from the page around. */
export function registerWritingSuggestions({drive, engineBrowser, mode, publish, publishFragment}) {
  const source = `component App:
  state quiet = true
  action flip:
    quiet = !quiet
  view:
    column:
      input aria-label="Plain" testId="plain"
      input writingsuggestions=false aria-label="Answer" testId="answer"
      textarea writingsuggestions=!quiet aria-label="Notes" testId="notes"
      input writingsuggestions=true aria-label="Letter" testId="letter"
      if quiet:
        input writingsuggestions="false" aria-label="Word" testId="word"
      else:
        input aria-label="Word" testId="word"
      button "Flip" press=flip testId="flip"
`;
  const read = page => page.evaluate(() => ['plain', 'answer', 'notes', 'letter', 'word'].map(id => {
    const n = document.querySelector('[data-testid=' + id + ']');
    return [n.getAttribute('writingsuggestions'), n.writingSuggestions, n.spellcheck].join(' ');
  }));

  test(`4 ${mode} writingsuggestions belongs to its own field and follows state`, async () => {
    await drive(engineBrowser('chromium'), publish('writing', mode, source), async page => {
      expect(await read(page)).toEqual([' true true', 'false false true', 'false false true', 'true true true', 'false false true']);
      await page.getByTestId('flip').click();
      expect(await read(page)).toEqual([' true true', 'false false true', 'true true true', 'true true true', ' true true']);
    });
  });
  test(`4 ${mode} a field without writingsuggestions keeps what the page around it says`, async () => {
    const host = html => `<!doctype html><title>Host</title><body writingsuggestions="false">${html}`;
    await drive(engineBrowser('chromium'), publishFragment('writing-fragment', mode, source, host), async page => {
      expect(await read(page)).toEqual([' false true', 'false false true', 'false false true', 'true true true', 'false false true']);
    });
  });
}

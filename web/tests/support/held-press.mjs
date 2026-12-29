import {expect, test} from 'bun:test';

export function registerHeldPress({browserEngines, drive, engineBrowser, expectReject, mode, publish, publishEmbed, seed, text}) {
  const source = `component App:
  state locked = false
  state heard = ""
  action toggle:
    locked = !locked
  action tap(id: string):
    heard = heard + id
  view:
    column:
      button "Keep" press=tap("B") testId="b"
      if locked:
        button "Confirm" press=tap("C") testId="confirm"
      button "Remove" press=tap("A") destructive=true disabled=locked testId="a"
      button "Toggle" press=toggle testId="toggle"
      text heard testId="log"
      input testId="field" aria-label="Name"
      text "Selection" testId="word"
      link "Follow" href="https://example.org/" testId="link"
`;
  const order = `component App:
  state ordered = "Order"
  action proof:
    ordered = ordered + " Proof"
  action send:
    ordered = ordered + " Send"
  view:
    column width="100%":
      row width="100%":
        button "Proof" width="50%" height=64 press=proof
        button "Send" width="50%" height=64 press=send
      text ordered testId="receipt"
`;
  if (mode === 'release') test('destroy disconnects the held button observer', async () => {
    await drive(engineBrowser('chromium'), publishEmbed(source), async page => {
      await page.getByTestId('a').hover();
      await page.mouse.down();
      expect(await page.evaluate(() => watches.size)).toBe(1);
      await page.evaluate(() => app.destroy());
      await page.mouse.up();
      expect(await page.evaluate(() => watches.size)).toBe(0);
    });
  });
  for (const engine of browserEngines.filter(e => e !== 'firefox')) {
    test(`${mode} ${engine} a held touch stays on Proof when Send moves under it`, async () => {
      const app = publish('order', mode, order);
      const resize = async page => {
        const proof = page.getByRole('button', {name:'Proof'});
        await proof.focus();
        if (engine === 'chromium') {
          const cdp = await page.context().newCDPSession(page);
          await cdp.send('Input.dispatchTouchEvent', {type:'touchStart', touchPoints:[{x:150,y:32}]});
          await page.setViewportSize({width:200,height:480});
          expect(await page.evaluate(() => document.elementFromPoint(150,32).textContent)).toBe('Send');
          await cdp.send('Input.dispatchTouchEvent', {type:'touchEnd', touchPoints:[]});
        } else {
          // WebKit exposes only a tap. Narrow the same row during pointerdown.
          await proof.evaluate(n => n.closest('button').onpointerdown = function() {
            this.parentElement.style.width = '200px';
          });
          await page.touchscreen.tap(150,32);
        }
        expect(await text(page, 'receipt'), 'receipt after release').toBe('Order');
        expect(await page.evaluate(() => document.activeElement.textContent)).toBe('Proof');
        await page.keyboard.press('Space');
        expect(await text(page, 'receipt')).toBe('Order Proof');
        await page.getByText('Send').tap();
        expect(await text(page, 'receipt')).toBe('Order Proof Send');
      };
      const run = mutate => drive(engineBrowser(engine), app, resize, mutate, undefined,
        {hasTouch:true, viewport:{width:600,height:480}});
      await run();
      await expectReject(() => run(html => seed(html, "'mousedown','click'", "'mousedown'")), 'receipt after release');
    });
    test(`${mode} ${engine} a held touch cannot focus or press a replacement button`, async () => {
      const app = publish('held-swap', mode, source.replace(' disabled=locked', ''));
      const touch = async page => {
        const a = page.getByTestId('a');
        await a.evaluate(n => n.onpointerdown = () => {
          document.querySelector('[data-testid=toggle]').click();
          document.querySelector('[data-testid=b]').focus();
        });
        await a.tap();
        expect(await page.evaluate(() => document.activeElement.dataset.testid), 'focus after release').toBe('b');
        expect(await text(page, 'log')).toBe('');
        await page.keyboard.press('Space');
        expect(await text(page, 'log')).toBe('B');
        await page.getByTestId('confirm').tap();
        expect(await text(page, 'log')).toBe('BC');
      };
      const run = (mutate, site = app) => drive(engineBrowser(engine), site, touch, mutate, undefined, {hasTouch:true});
      await run(undefined, publish('held', mode, source));
      await run();
      if (mode === 'release') {
        const large = publish('held-lazy', mode, source + '      text heard\n'.repeat(600));
        await run(html => {
          expect(html.includes('function _boot(')).toBe(true);
          return html;
        }, large);
      }
      await expectReject(() => run(html => seed(html, "'pointerdown','mousedown'", "'pointerdown'")), 'focus after release');
    });
    test(`${mode} ${engine} held button tracking leaves native gestures alone`, async () => {
      await drive(engineBrowser(engine), publish('held', mode, source), async page => {
        if (engine === 'chromium') {
          const {x,y} = await page.getByTestId('word').boundingBox();
          const cdp = await page.context().newCDPSession(page);
          await cdp.send('Input.synthesizeTapGesture', {x:x+20, y:y+9, duration:850, gestureSourceType:'touch'});
          expect(await page.evaluate(() => String(getSelection()))).toBe('Selection');
        }
        // Give the trusted pointer event a Text target, which has no closest().
        await page.evaluate(() => document.addEventListener('pointerdown', e => {
          Object.defineProperty(e, 'target', {value:document.createTextNode('Selection')});
        }, {capture:true, once:true}));
        await page.getByTestId('field').tap();
        await page.keyboard.type('abc');
        expect(await page.getByTestId('field').inputValue()).toBe('abc');
        await page.route('https://example.org/', route => route.fulfill({body:'followed'}));
        await page.getByTestId('link').tap();
        await page.waitForURL('https://example.org/');
      }, undefined, undefined, {hasTouch:true, isMobile:true});
    });
    test(`${mode} ${engine} disabling a held button cancels only its own press`, async () => {
      const mouse = async page => {
        const toggle = () => page.getByTestId('toggle').evaluate(n => n.click());
        const a = page.getByTestId('a');
        for (const button of [a, page.getByTestId('b')]) {
          await button.hover();
          await page.mouse.down();
          await toggle();
          expect(await a.isDisabled()).toBe(true);
          await toggle();
          await page.mouse.up();
        }
        expect(await text(page, 'log'), 'held mouse').toBe('B');
        await a.click();
        await a.press('Enter');
        expect(await text(page, 'log')).toBe('BAA');
      };
      const run = mutate => drive(engineBrowser(engine), publish('held', mode, source), mouse, mutate);
      await drive(engineBrowser(engine), publish('held-fixed', mode,
        source.replace(/      if locked:[^]*?\n      button "Remove"/, '      button "Remove"')), mouse);
      await run();
      await expectReject(() => run(html => seed(html, "['disabled']", "['unused']")), 'held mouse');
    });
  }
}

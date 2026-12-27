import assert from 'node:assert/strict';

// Like web/tests/turn-correctness-browser.test.mjs, dispatch a click while
// the editor is still focused. A pointer down would blur it too soon.
export async function guardedTurn(check) {
  async function exercise(page,snapshot) {
    const url=page.url();
    await page.addInitScript(()=>{
      window.answers=[];
      window.fetch=input=>{
        if (String(input)!=='https://session.example/check') throw Error('unexpected source');
        return new Promise(done=>answers.push(ok=>done(Response.json({ok}))));
      };
    });
    const state=()=>page.evaluate(()=>[
      location.pathname,
      navigation.currentEntry.getState().router.stack.map(row=>[row[0],row[1]]),
      ['home','waiting','detail','login'].flatMap(id=>{
        const el=document.querySelector('[data-testid="'+id+'"]');
        return el ? [el.closest('[inert]') ? id+' below' : id] : [];
      })
    ]);
    for (const after of ['visit','leave',null]) {
      await page.goto(url);
      await page.waitForFunction(()=>answers.length===1);
      await page.evaluate(()=>answers.shift()(true));
      await page.getByTestId('allowed').filter({hasText:'true'}).waitFor();
      await page.evaluate(refuse=>{
        const {pushState,replaceState}=history;
        if (refuse) history.pushState=history.replaceState=()=>{ throw new DOMException('refused','SecurityError'); };
        try {
          document.querySelector('[data-testid=sign-out]').focus();
          document.querySelector('[data-testid=visit]').click();
        } finally { Object.assign(history,{pushState,replaceState}); }
      },!!after);
      if (after) {
        assert.deepEqual(await state(),['/',[[0,'home']],['home']]);
        assert.equal(await page.evaluate(()=>answers.length),0);
        if (snapshot && after==='visit') await snapshot('refused');
        await page.getByTestId(after).click();
        assert.deepEqual(await state(),after==='visit' ?
          ['/detail',[[0,'home'],[1,'detail']],['home below','detail']] :
          ['/login',[[0,'home'],[2,'login']],['home below','login']]);
        if (snapshot) await snapshot(after);
      } else {
        assert.deepEqual(await state(),['/detail',[[2,'home'],[3,'detail']],['waiting']]);
        await page.waitForFunction(()=>document.activeElement.localName==='main',null,{timeout:3500});
        assert.equal(await page.evaluate(()=>document.activeElement.localName),'main');
        if (snapshot) await snapshot('pending');
        await page.waitForFunction(()=>answers.length===1);
        await page.evaluate(()=>answers.shift()(false));
        await page.getByTestId('login').waitFor();
        assert.deepEqual(await state(),['/login',[[2,'home'],[4,'login']],['home below','login']]);
        if (snapshot) await snapshot('redirect');
      }
    }
  }
  await check('fixtures/turn-blur-guard',(_,page)=>exercise(page),'web/tests',null,null,exercise);
}

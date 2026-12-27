import assert from 'node:assert/strict';
import { mockChat, waitForSave } from './test-chat.mjs';

export async function mockHistory(page) {
  await mockChat(page);
  await page.addInitScript(()=>{
    let attempts=0;
    window.showOpenFilePicker=async ()=>{
      if (attempts++===0) throw new DOMException('No selection','AbortError');
      const canvas=document.createElement('canvas');
      canvas.width=8; canvas.height=6;
      canvas.getContext('2d').fillRect(1,1,5,4);
      const photo=canvas.toDataURL('image/png').split(',')[1];
      const messages=[
        {role:'user',content:'Hello'},
        {role:'assistant',content:'**Green**.',images:[photo]},
        {role:'user',content:'First\n'+'wrapped line\n'.repeat(42)+'Find me\nFinal find me'},
        ...Array.from({length:40},(_,i)=>({role:'assistant',content:'Item '+i})),
      ];
      const data=attempts===2 ? 'a'.repeat(1048577) : JSON.stringify({messages});
      return [{getFile:async()=>new File([data],'Messages.json',{type:'application/json'})}];
    };
  });
}

export async function tryHistory(page,id,capture) {
  const tap=name=>id(name).click();
  const body=async value=>id('body').filter({hasText:value}).waitFor();
  await tap('retry');
  await id('failed').waitFor();
  await tap('retry');
  await body('Hello');
  assert.equal(await page.title(),'Chat history');
  assert.match(await page.locator('meta[http-equiv="Content-Security-Policy"]').getAttribute('content'),
    /default-src 'none'.*img-src data:/);
  await id('choose-1').waitFor();
  assert.equal(await id('choose-42').count(),0);
  await capture();
  await tap('choose-1');
  await body('**Green**.');
  await tap('format-reply');
  assert.equal(await id('body').locator('strong').innerText(),'Green');
  await tap('copy');
  await tap('note');
  await waitForSave(page,1);
  const state=await page.evaluate(()=>window.testChat);
  assert.deepEqual(state.copied,['**Green**.']);
  assert.deepEqual(state.saved,[['Message 2.md','**Green**.']]);
  assert.equal(state.writes.length,0);
  await tap('view-image');
  await id('photo').evaluate(el=>el.decode());
  assert.equal(await id('photo').evaluate(el=>el.naturalWidth),8);
  await tap('size');
  await capture();
  await page.keyboard.press('Escape');
  await page.keyboard.press('Escape');
  await body('**Green**.');
  await tap('star');
  await tap('stars');
  await tap('save-stars');
  await waitForSave(page,2);
  const [filename,markdown]=await page.evaluate(()=>window.testChat.saved.at(-1));
  assert.equal(filename,'Starred.md');
  assert(markdown.includes('## Assistant (#2, 1 image omitted)'));
  await tap('stars');
  await tap('latest');
  await body('Item 39');
  await id('choose-42').waitFor();
  await page.keyboard.press('Home');
  await body('Hello');
  await page.keyboard.press('Control+f');
  assert(await id('search').evaluate(el=>document.activeElement===el));
  await id('search').fill('find me');
  await id('hit-count').filter({hasText:'1 of 2'}).waitFor();
  await id('search').press('Enter');
  assert.equal(await id('hit-count').innerText(),'2 of 2');
  await tap('read-here');
  await id('matched-line').filter({hasText:'Final find me'}).waitFor();
  await page.keyboard.press('Shift+F3');
  // At the narrow size this fixed-width toolbar can collapse the line label.
  assert.equal(await id('match-place').textContent(),'Line 44');
  await id('matched-line').filter({hasText:'Find me'}).waitFor();
  await capture();
  await tap('context');
  await tap('context');
  await id('search').fill('');
  await tap('read');
  await id('text-3').waitFor();
  const gap=await id('text-3').evaluate(el=>{
    const row=el.closest('[role="listitem"]');
    return row.nextElementSibling ? row.nextElementSibling.getBoundingClientRect().top-row.getBoundingClientRect().bottom : 0;
  });
  assert(Math.abs(gap)<1);
  await tap('details-2');
  await body('**Green**.');
}

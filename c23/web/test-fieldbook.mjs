import assert from 'node:assert/strict';

export async function mockBook(page) {
  await page.addInitScript(()=>{
    window.open=(...args)=>{ window.opened=args; };
    // Drive the contract's one-second timer explicitly to avoid a save
    // in the middle of an edit, even on a busy machine.
    const schedule=window.setTimeout;
    window.setTimeout=(fn,delay,...args)=>{
      if (delay!==1000) return schedule(fn,delay,...args);
      window.tick=fn;
      return -1;
    };
  });
}

export async function tryFieldbook(page,id,capture) {
  const tap=name=>id(name).click();
  const tick=()=>page.evaluate(()=>window.tick());
  const title='Field notes';
  const body='# Heading\n**Saved** locally 📝\n'+('notebook '.repeat(190))+'<img src="/hidden">';
  const snapshot=()=>page.evaluate(()=>localStorage.getItem('com.exact.fieldbook.v1'));
  await tap('new-note-btn');
  await id('sheet-title-input').fill(title);
  await id('sheet-tags-input').fill('field, birds');
  await id('sheet-folder').getByText('Work').click();
  await capture();
  await tap('sheet-create');
  assert.equal(await id('editor-title').inputValue(),title);
  await id('editor-body').fill(body);
  await id('unsaved-indicator').waitFor();
  await page.reload();
  await id('editor-body').waitFor();
  assert.equal(await id('editor-body').inputValue(),body);
  await tap('save-note');
  await id('save-state').filter({hasText:'Saved to library'}).waitFor();
  assert.match(await id('word-count').innerText(),/^19\d words$/);
  await id('editor-body').fill('Temporary text');
  await tap('revert-note');
  assert.equal(await id('editor-body').inputValue(),body);
  await tap('preview-btn');
  assert.equal(await id('markdown-preview').locator('strong').innerText(),'Saved');
  assert.equal(await id('markdown-preview').locator('img').count(),0);
  await capture();
  await tap('preview-btn');
  await tap('pin-btn');
  await tick();
  await tap('folder-pinned');
  const row=page.getByRole('button',{name:title,exact:true});
  await row.click();
  await tap('folder-work');
  await id('search-input').fill('ZZZ-none');
  await id('empty-list').waitFor();
  await tap('clear-search');
  await row.click();
  await tap('duplicate-btn');
  await tap('delete-btn');
  await tap('delete-cancel');
  await tap('delete-btn');
  await tap('delete-confirm-btn');
  await row.click();
  await tap('mode-short');
  assert.equal(await id('timer-display').innerText(),'05:00');
  await tap('timer-toggle');
  await tick();
  assert.equal(await id('timer-display').innerText(),'04:59');
  await tap('timer-reset');
  await tap('new-window');
  assert.deepEqual(await page.evaluate(()=>window.opened),[page.url(),'_blank','noopener,noreferrer']);
  await page.reload();
  await row.click();
  assert.equal(await id('editor-body').inputValue(),body);
  const saved=await snapshot();
  await id('editor-body').fill('Unsaved local draft');
  assert.notEqual(saved,await snapshot());
  // A second window publishes the previous committed revision.
  await page.evaluate(data=>{
    const key='com.exact.fieldbook.v1';
    localStorage.setItem(key,data);
    window.dispatchEvent(new StorageEvent('storage',{key,newValue:data}));
  },saved);
  await page.getByRole('alert').filter({hasText:'another window'}).waitFor();
  await tick();
  assert.equal(await id('editor-body').inputValue(),'Unsaved local draft');
  assert.equal(await snapshot(),saved);
  await page.reload();
  await id('editor-body').waitFor();
  await page.evaluate(()=>{
    const key='com.exact.fieldbook.v1';
    const notes=Array.from({length:45},(_,i)=>({
      id:i+1,revision:i+1,title:'Entry '+(i+1),folder:'inbox',tags:'',body:'Body '+(i+1),pinned:false,done:false
    }));
    const data=JSON.stringify({generation:45,notes,draft:null});
    localStorage.setItem(key,data);
    window.dispatchEvent(new StorageEvent('storage',{key,newValue:data}));
  });
  await id('note-row-45').waitFor();
  assert(await page.locator('[data-testid^=note-row-]').count()<40);
  await id('notes-scroll').getByRole('list').evaluate(el=>el.scrollTop=el.scrollHeight);
  await tap('note-row-6');
  assert.equal(await id('editor-body').inputValue(),'Body 6');
  await tap('next-page');
  await tap('note-row-1');
  assert.equal(await id('editor-body').inputValue(),'Body 1');
}

import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

export function mockNotes() {
  const data=name=>JSON.parse(readFileSync('../apps/notes/data/'+name+'.json','utf8'));
  const headers={'access-control-allow-origin':'*','access-control-allow-methods':'GET, PATCH, OPTIONS',
    'access-control-allow-headers':'content-type'};
  let saved=false, release;
  return {
    writes:[], reads:[], fail:new Set(), pinned:false, defer:false,
    resume() { this.defer=false; release?.(); },
    async request(route,url) {
      const req=route.request(), name=url.pathname;
      const reply=(json,status=200)=>route.fulfill({headers,json,status});
      if (req.method()==='OPTIONS') return reply({});
      if (req.method()==='PATCH') {
        this.writes.push([name,req.postDataJSON(),req.headers()['content-type']]);
        if (this.writes.length===1) return reply({},500);
        if (name==='/notes/2') {
          saved=true;
          return reply(data('note-2-saved'));
        }
        return reply({id:1,title:req.postDataJSON().title});
      }
      if (req.method()!=='GET') return route.abort();
      this.reads.push(name);
      if (this.fail.delete(name)) return reply({},500);
      if (name==='/notes') {
        if (this.pinned) return reply([{id:1,title:'Groceries',pinned:true},{id:2,title:'Ideas'},
          {id:3,title:'Books',pinned:false}]);
        return reply(data(saved?'notes-saved':'notes'));
      }
      if (name==='/notes/1') {
        if (this.defer) await new Promise(resolve=>{release=resolve;});
        return reply(data('note-1'));
      }
      if (name==='/notes/2') return reply(data(saved?'note-2-saved':'note-2'));
      return route.abort();
    }
  };
}

export async function tryNotes(page,id,notes,capture,variant) {
  const tap=name=>id(name).click();
  const origin=new URL(page.url()).origin;
  const title=value=>page.waitForFunction(value=>
    document.querySelector('[data-testid="title"]')?.value===value,value);
  assert.equal(await id('title-1').innerText(),'Groceries');
  assert.equal(await id('title-1').evaluate(el=>getComputedStyle(el).color),'rgb(29, 78, 216)');
  notes.defer=true;
  const first=page.waitForRequest('https://notes.example/notes/1');
  await tap('row-1');
  await first;
  await tap('save');
  assert.equal(notes.writes.length,0);
  await page.goBack();
  await tap('row-2');
  notes.resume();
  await title('Ideas');
  await capture();
  await id('title').fill('Ideas, sorted');
  await tap('save');
  await id('error').waitFor();
  await capture();
  // The error clears when the retry starts. Wait for the successful PATCH
  // before checking the bodies and navigating away.
  const retry = page.waitForResponse(res => res.url()==='https://notes.example/notes/2'
    && res.request().method()==='PATCH' && res.ok());
  await tap('save');
  await retry;
  await id('error').waitFor({state:'hidden'});
  assert.deepEqual(notes.writes.map(([url,json])=>[url,json]),[
    ['/notes/2',{id:'2',title:'Ideas, sorted'}],['/notes/2',{id:'2',title:'Ideas, sorted'}]
  ]);
  assert(notes.writes.every(([, ,type])=>type.startsWith('application/json')));
  await page.goBack();
  await id('title-2').filter({hasText:'Ideas, sorted'}).waitFor();
  await capture();
  if (variant==='reference') return;
  notes.fail=new Set(['/notes','/notes/1']);
  await page.goto(origin+'/notes/1');
  await id('retry-list').waitFor();
  await id('retry-detail').waitFor();
  await id('title').fill('Remember this');
  await tap('retry-detail');
  await id('retry-detail').waitFor({state:'hidden'});
  assert(await id('retry-list').isVisible());
  await tap('retry-list');
  await id('retry-list').waitFor({state:'hidden'});
  assert.equal(await page.getByLabel('Title').inputValue(),'Remember this');
  await id('title').fill('');
  const saved=page.waitForRequest(req=>req.method()==='PATCH');
  await tap('save');
  assert.deepEqual((await saved).postDataJSON(),{id:'1',title:''});
  notes.pinned=true;
  await page.goto(origin+'/unknown');
  await id('not-found').waitFor();
  await tap('not-found-home');
  await id('row-3').waitFor();
  assert(await id('pinned-1').isVisible());
  assert.equal(await id('pinned-2').count(),0);
  assert.equal(await id('pinned-3').count(),0);
}

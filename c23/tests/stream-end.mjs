// End-of-stream cases from web/tests/live-replies-browser.test.mjs.
// Extract only the original Contract and use the same six expectations.
import assert from 'node:assert/strict';
import {execFileSync,spawnSync} from 'node:child_process';
import {readFileSync,writeFileSync} from 'node:fs';
import {join} from 'node:path';

export async function streamEnd(browser,app) {
  const tests=readFileSync('../web/tests/live-replies-browser.test.mjs','utf8');
  const source=tests.match(/(type Message = \{ text: string \}\nsource chat\(\)[^\x60]+?button "Again" press=again testId="again"\n)/)?.[1];
  assert.ok(source,'Missing original stream end Contract');
  const input=join(app,'app.contract');
  const options={app:{id:'dev.exact.ends',name:'Ends'},event_streams:{message:{on_event:'received',on_end:'ended'}}};
  const configure=changes=>writeFileSync(join(app,'app.json'),JSON.stringify({...options,
    event_streams:{message:{...options.event_streams.message,...changes}}}));
  writeFileSync(input,source);
  for (const change of [{on_end:'again'},{on_end:'missing'},{idle_ms:99},{idle_ms:3600001}]) {
    configure(change);
    const refused=spawnSync('build/contract',['--web',input],{encoding:'utf8'});
    assert.equal(refused.status,1,refused.stderr);
    assert.match(refused.stderr,/stream/);
  }
  configure({});
  execFileSync('make',['-s','web','APP='+input],{stdio:'inherit'});
  const body=readFileSync('build/web/index.html');
  const cases=[
    [false,[],['ready','placeholder','placeholder','']],
    [false,['a'],['ready','current','current','a']],
    [true,['a'],['failed','current','none','a']],
    [true,[],['failed','placeholder','none','']],
    [false,['a','zero'],['failed','current','current','a']],
    [true,['a','zero'],['failed','current','none','a']],
  ];
  for (const [broken,events,want] of cases) {
    const page=await browser.newPage();
    page.setDefaultTimeout(5000);
    await page.route('**/*',route=>route.fulfill({contentType:'text/html',body}));
    await page.addInitScript(()=>{
      globalThis.fetch=async()=>new Response(new ReadableStream({start(control){
        globalThis.play=({texts,open})=>{
          for (const text of texts)
            control.enqueue(new TextEncoder().encode('data: '+JSON.stringify({text})+'\n\n'));
          if (!open) control.close();
        };
      }}),{headers:{'Content-Type':'text/event-stream'}});
    });
    try {
      await page.goto('https://ends.invalid/');
      await page.waitForFunction(()=>!!globalThis.play);
      if (broken) await page.getByTestId('break').click();
      await page.evaluate(texts=>play({texts}),events);
      const status=()=>page.waitForFunction(()=>document.querySelector('[data-testid=status]').textContent!=='waiting');
      await status();
      const read=id=>page.getByTestId(id).textContent();
      assert.deepEqual(await Promise.all(['status','current','atEnd','seen'].map(read)),want);
      if (!events.length && !broken) for (const texts of [['a'],[]]) {
        await page.evaluate(()=>{delete globalThis.play;});
        await page.getByTestId('again').click();
        await page.waitForFunction(()=>!!globalThis.play);
        await page.evaluate(texts=>play({texts,open:!!texts.length}),texts);
        await status();
        assert.equal(await read('current'),'current');
      }
    } finally { await page.close(); }
  }
  console.log('PASS six original stream endings, repeated subscription and invalid declarations');
}

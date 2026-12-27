import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {mkdtempSync,readFileSync,rmSync,writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';

// Same literals as requests_numeric_wire_matches_runner. Do not compare
// parsed JSON alone. An Int endpoint can reject 24.0 even though 24.0===24.
const numbers=[
  ['24','24'], ['24.5','24.5'], ['-0','0'], ['9007199254740993','9007199254740992'],
  ['1000000000000000100','1000000000000000100'], ['1e21','1e+21'],
  ['1e20','100000000000000000000'], ['1e16','10000000000000000'], ['1e-5','0.00001'],
  ['1e-6','0.000001'], ['1e-7','1e-7'], ['-24','-24']
];

function compile(file) {
  execFileSync('make',['-s','web','APP='+file],{stdio:'inherit'});
  return readFileSync('build/web/index.html');
}

export async function requestValues(check) {
  const requests=[];
  let deny=false;
  await check('request-values',async (get,page)=>{
    async function verify(number,after=null,query) {
      await get('answer').filter({hasText:'accepted'}).waitFor();
      assert.equal(requests.length,1);
      const req=requests.shift();
      const value=encodeURIComponent(number);
      assert.equal(req.method(),'POST');
      assert.equal(req.url(),'https://requests.example/read/'+value+'?n='+value);
      const headers=req.headers();
      assert.equal(headers['x-client'],'page');
      assert.equal(headers['x-schema'],number);
      assert.equal(headers['content-type'],'application/json');
      const payload={absent:null,present:'yes',values:[Number(number),24.5],zeta:'quote" slash\\ line\n tab\t é'};
      const variables={after,alpha:Number(number),payload,zeta:'a/b ?'};
      assert.equal(req.postData(),JSON.stringify(query?{query,variables}:variables));
      assert.equal(await get('numeric-text').textContent(),number);
      assert.equal(await get('numeric-input').inputValue(),number);
      assert.equal(await get('numeric-input').getAttribute('aria-valuenow'),number);
      assert.equal(await get('number-'+number).textContent(),'Number');
    }
    await verify('24');
    if (!process.env.EXACT_REQUEST_VALUES) return;
    // Each literal is part of the Contract. Compile a fresh document instead
    // of editing the Wasm or rewriting bytes sent by the host.
    const source=readFileSync('../web/tests/request-values.contract','utf8');
    const dir=mkdtempSync(join(tmpdir(),'exact-c23-values-'));
    try {
      const file=join(dir,'app.contract');
      let body;
      await page.route('https://views.invalid/',route=>route.fulfill({body,contentType:'text/html'}));
      async function load(text) {
        writeFileSync(file,text);
        body=compile(file);
        await page.reload();
      }
      for (const [literal,number,field='absent'] of [...numbers.slice(1),['24','24','present']]) {
        await load(source.replaceAll('${24}','${'+literal+'}')
          .replace('values=[24, 24.5]','values=['+literal+', 24.5]')
          .replace('draft, 24, draft.absent','draft, '+literal+', draft.'+field));
        await verify(number,field==='present'?'yes':null);
      }
      const query='query($alpha: Int!) { answer(first: $alpha) { title } }';
      await load(source.replace('  method "POST"\n','').replace('  body json','  graphql "'+query+'"'));
      await verify('24',null,query);

      // A JSON header-only argument must not enter the body. When the
      // URL also uses it, the body carries it and the URL escapes it.
      const app=readFileSync('../apps/web-fixture/requests/app.contract','utf8')
        .replaceAll('header "X-Schema" "one"','header "X-Schema" "{zeta} {alpha}"');
      for (const carried of [true,false]) {
        const text=carried?app:app.replaceAll('/{zeta}"','/item"').replace('Answer refreshes','Answer queue refreshes');
        await load(text);
        await get('answer').filter({hasText:'accepted'}).waitFor();
        deny=!carried;
        await get('save').click();
        if (deny) await get('failure').filter({hasText:'write: HTTP 403 from https://requests.example'}).waitFor();
        else await get('saved').filter({hasText:'accepted'}).waitFor();
        await get('reading').filter({hasText:'false'}).waitFor();
        deny=false;
        const payload={absent:null,present:'yes',values:[1,1.5,1000000000000000100],zeta:'nested'};
        assert.equal(requests.length,3);
        for (const path of ['read','write','read']) {
          const req=requests.shift();
          assert.equal(req.url(),'https://requests.example/'+path+'/'+(carried?'a%2Fb%20%3F':'item'));
          assert.equal(req.headers()['x-schema'],'a/b ? 1');
          assert.equal(req.postData(),JSON.stringify(carried?{payload,zeta:'a/b ?'}:{payload}));
        }
      }
      // An unsafe runtime value must never reach fetch. The user can
      // still edit the input and retry, even when only the header changes.
      const editable=source.replace('  state draft','  state key = "ok"\n  state draft')
        .replace('  header "X-Schema" "{alpha}"','  header "X-Schema" "{zeta} {alpha}"')
        .replace('read("a/b ?", draft','read(key, draft')
        .replace('  view:', '  derive broken = failed(answer)\n  view:')
        .replace('      text answer.title','      input bind=key aria-label="Key" testId="key"\n      text `${broken}` testId="broken"\n      text answer.title')
        .replace('  view:', '  action invalid:\n    key = "a\\nb"\n  view:')
        .replace('      text answer.title', '      button "Invalid" press=invalid testId="invalid"\n      text answer.title');
      await load(editable);
      await get('answer').filter({hasText:'accepted'}).waitFor();
      await get('invalid').click();
      await get('broken').filter({hasText:'true'}).waitFor();
      assert.equal(requests.length,1);
      await get('key').fill('fixed');
      await get('answer').filter({hasText:'accepted'}).waitFor();
      assert.deepEqual(requests.map(r=>r.headers()['x-schema']),['ok 24','fixed 24']);
      assert.equal(requests[0].postData(),requests[1].postData());
    } finally { rmSync(dir,{recursive:true,force:true}); }
  },'web/tests',page=>page.route('https://requests.example/**',route=>{
    requests.push(route.request());
    const status=deny && route.request().url().includes('/write/') ? 403 : 200;
    return route.fulfill({status,json:{data:{answer:{title:'accepted'}}},headers:{'Access-Control-Allow-Origin':'*'}});
  }));
}

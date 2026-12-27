// Repeat the document and navigation cases in web/tests/root-browser.test.mjs.
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';

async function expectHead(page,expected,file) {
  const html=file && readFileSync('build/web/'+file,'utf8');
  const actual=await page.evaluate(html=>{
    const doc=html ? new DOMParser().parseFromString(html,'text/html') : document;
    const head={title:doc.title};
    for (const [key,selector,attr] of [
      ['description','meta[name=description]','content'],
      ['robots','meta[name=robots]','content'],
      ['image','meta[property="og:image"]','content'],
      ['canonical','link[rel=canonical]','href']
    ]) {
      const tags=doc.head.querySelectorAll(selector);
      if (tags.length>1) throw Error('Duplicate '+selector);
      if (tags.length) head[key]=tags[0].getAttribute(attr);
    }
    if (doc.head.querySelectorAll('title').length!==1) throw Error('Expected one title');
    return head;
  },html);
  assert.deepEqual(actual,expected,file);
}

export async function documentHeads(check) {
  for (const name of ['counter-head','standalone-head']) {
    await check(name,async (get,page)=>{
      for (let i=0;i<3;i++) {
        if (i===1) await page.evaluate(()=>document.head.querySelectorAll(
          'title,meta[name=description],meta[name=robots]').forEach(n=>n.remove()));
        if (i) await get('change').click();
        const expected={title:'Count '+i};
        if (name==='standalone-head') Object.assign(expected,{
          description:'Outer description '+i,canonical:'/counts/'+i,
          image:i%2?'/odd.png':'/even.png',robots:i>1?'noindex':'all'
        });
        await expectHead(page,expected);
        if (!i) await expectHead(page,expected,'index.html');
      }
    },'web/tests');
  }
  await check('root-head',async (get,page)=>{
    const description='Outer description';
    const home={title:'Home & room',description,robots:'noindex',
      image:'https://example.com/home.png',canonical:'https://example.com/?a=1&b=2'};
    const changed={title:'Changed',description:'Changed description',robots:'nofollow',
      image:'/updated.png',canonical:'/updated'};
    const detail={title:'Deep <title>',description};
    const empty={title:''}; // Standalone Contract directory has no app.json.
    const missing={title:'Missing',description};
    const routes=JSON.parse(readFileSync('build/web/routes.json','utf8'));
    for (const [file,head,status] of [['index.html',home],['detail/index.html',detail,503],
        ['empty/index.html',empty],['404.html',missing,404]]) {
      await expectHead(page,head,file);
      const row=routes.find(r=>r.document===file && !r.redirect);
      assert.ok(row,file);
      assert.equal(row.status,status,file);
    }
    await expectHead(page,home);
    await get('change').evaluate(el=>el.click());
    await expectHead(page,changed);
    for (const [path,expected] of [['/detail',detail],['/empty',empty],['/missing',missing],['/',changed]]) {
      await page.evaluate(path=>navigation.navigate(path).finished.then(()=>{}),path);
      await page.evaluate(()=>new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve))));
      assert.equal(new URL(page.url()).pathname,path);
      await expectHead(page,expected);
      assert.equal(await get('navigator').evaluate(el=>el===document.activeElement),path!=='/');
    }
    await get('detail').click();
    await expectHead(page,detail);
    await page.goBack();
    await expectHead(page,changed);
    const body=readFileSync('build/web/detail/index.html');
    await page.route('**/detail/index.html',r=>r.fulfill({body,contentType:'text/html'}));
    await page.goto('https://views.invalid/detail/index.html');
    await get('navigator').waitFor();
    await expectHead(page,detail);
  },'web/tests');
}

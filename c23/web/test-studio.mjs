import assert from 'node:assert/strict';

export const studioOrigin = 'http://127.0.0.1:4740';

export async function board(page) {
  // Stand in for the server's global boot script using a harmless marker.
  await page.addInitScript(() => {
    const next = window.fetch;
    window.fetch = function(url, options) {
      const request = new Request(url,options);
      if (request.method === 'POST' && new URL(request.url).origin === location.origin)
        request.headers.set('X-Studio-Test','wrapped');
      return next.call(this,request);
    };
  });
  let live = false, reads = 0, ink = '#102030';
  const actions = [];
  const fixture = {
    actions,
    get reads() { return reads; },
    async request(route,url) {
      const req = route.request();
      if (url.pathname === '/board' && req.method() === 'GET') {
        const current = ++reads >= 2;
        const home = {
          name:'home', host:'Web', live, refreshing:!current, current, refused:null,
          preview:{design:'sample',preview:{url:'/home',seen:[
            {texts:{test_id:'title', texts:['One','Two']},style:null},
            {texts:null,style:{test_id:'note',property:'color',value:ink}},
          ]}},
        };
        const details = {name:'details',host:'Linux',live:false,refreshing:false,current:false,
          refused:'No preview available',preview:null};
        return route.fulfill({json:{design:'sample',bounds:{live:1,refreshes:1},cards:[home,details]}});
      }
      if (req.method() !== 'POST' || !['/select/home','/deselect/home','/select/details','/edit'].includes(url.pathname))
        return route.abort();
      const headers = req.headers();
      actions.push({ path:url.pathname, wrapped:headers['x-studio-test'], type:headers['content-type'], body:req.postData() });
      if (url.pathname === '/select/details') return route.fulfill({json:{accepted:false,
        refused:{code:'limit',message:'Live card limit',fix:'Deselect a card'}}});
      if (url.pathname === '/edit') {
        const edit = req.postDataJSON();
        if (edit.value === 'invalid') return route.fulfill({status:409,body:'Conflict'});
        ink = edit.value;
      } else live = url.pathname === '/select/home';
      return route.fulfill({json:{accepted:true,refused:null}});
    },
  };
  return fixture;
}

export async function studio(page,id,fixture,capture) {
  const visible = text => page.getByText(text,{exact:true}).waitFor();
  await visible('current');
  assert.equal(fixture.reads,2);
  await page.waitForTimeout(350);
  assert.equal(fixture.reads,2);
  assert.equal(await id('cards').evaluate(el=>getComputedStyle(el).display),'grid');
  await visible('One · Two');
  await visible('color #102030');
  await id('select-home').click();
  await id('deselect-home').waitFor();
  assert.equal(await id('live-home').innerText(),'live');
  await id('select-details').click();
  await visible('Live card limit');
  await visible('Deselect a card');
  await capture();
  await id('deselect-home').click();
  await id('select-home').waitFor();
  await id('colour').fill('#346789');
  await id('edit').click();
  await visible('color #346789');
  await capture();
  await id('colour').fill('invalid');
  await id('edit').click();
  await page.getByRole('alert').filter({hasText:/409|conflict/i}).waitFor();
  assert.deepEqual(fixture.actions.map(item=>item.path),
    ['/select/home','/select/details','/deselect/home','/edit','/edit']);
  for (const {path,wrapped,type,body} of fixture.actions) {
    assert.equal(wrapped,'wrapped');
    if (path === '/edit') {
      assert.match(type,/application\/json/);
      assert.equal(JSON.parse(body).token,'note.ink');
    } else assert(!body);
  }
}

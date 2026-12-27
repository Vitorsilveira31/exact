import assert from 'node:assert/strict';

export async function mockChat(page) {
  await page.addInitScript(()=>{
    const calls=window.testChat={reads:0,writes:[],copied:[],saved:[]};
    Object.defineProperty(navigator,'clipboard',{value:{
      async writeText(text) { calls.copied.push(text); }
    }});
    const blobs=new Map();
    URL.createObjectURL=blob=>{const id='blob:local-'+blobs.size;blobs.set(id,blob);return id;};
    URL.revokeObjectURL=id=>blobs.delete(id);
    HTMLAnchorElement.prototype.click=async function() {
      calls.saved.push([this.download,await blobs.get(this.href).text()]);
    };
    window.fetch=async (url,options)=>{
      if (options.credentials!=='omit' || options.redirect!=='error' || options.referrerPolicy!=='no-referrer')
        throw Error('Incorrect network policy');
      if (url==='http://127.0.0.1:11434/api/tags' && options.method==='GET') {
        if (!calls.reads++) return Response.json({},{status:503});
        return Response.json({models:[{name:'sample',size:3300000000},{name:'',size:1}]});
      }
      if (url!=='http://127.0.0.1:11434/api/chat' || options.method!=='POST' ||
          options.headers['Content-Type']!=='application/json') throw Error('Unexpected model endpoint');
      const body=JSON.parse(options.body);
      calls.writes.push(body);
      const part=(content,done)=>({message:{role:'assistant',content},done});
      if (!body.stream) return Response.json(part('**Green**.',true));
      return new Response(new ReadableStream({
        start(controller) {
          if (calls.writes.length===3) {
            options.signal.addEventListener('abort',()=>{calls.cancelled=true;controller.error(Error('Cancelled'));});
            return;
          }
          const encoder=new TextEncoder();
          const first=encoder.encode(JSON.stringify(part('Café',false))+'\n');
          const split=first.indexOf(0xc3)+1;
          controller.enqueue(first.slice(0,split));
          controller.enqueue(first.slice(split));
          window.finishStream=()=>{
            controller.enqueue(encoder.encode(JSON.stringify(part('!',true))));
            controller.close();
          };
        }
      }));
    };
  });
}

// The browser click completes before the mock finishes reading Blob.text().
export async function waitForSave(page, count) {
  await page.waitForFunction(n=>window.testChat.saved.length>=n,count);
}

export async function tryChat(page,id,capture) {
  const tap=name=>id(name).click();
  const calls=()=>page.evaluate(()=>window.testChat);
  const focused=name=>id(name).evaluate(el=>el===document.activeElement);
  assert.deepEqual(await calls(),{reads:0,writes:[],copied:[],saved:[]});
  await tap('connect');
  await id('failed').waitFor();
  await tap('connect');
  await id('model-0').waitFor();
  assert.equal(await id('size-0').innerText(),'3.3 GB');
  assert(await id('model-1').isDisabled());
  await capture();
  await tap('model-0');
  await id('selected').filter({hasText:'sample'}).waitFor();
  assert(await id('review').isDisabled());
  const draft=id('draft');
  assert.equal(await draft.getAttribute('maxlength'),'4096');
  const long='Line one\n'+'á'.repeat(3000);
  await draft.fill(long);
  await tap('review');
  assert.equal(await id('outgoing').textContent(),long);
  assert(await focused('review-text'));
  await page.keyboard.press('Escape');
  assert(await focused('draft'));
  await draft.fill('Tea?');
  await tap('review');
  assert.equal((await calls()).writes.length,0);
  await capture();
  await tap('send');
  await id('reply').filter({hasText:'**Green**.'}).waitFor();
  assert.deepEqual((await calls()).writes,[{model:'sample',messages:[{role:'user',content:'Tea?'}],stream:false}]);
  await tap('format-reply');
  assert.equal(await id('reply').locator('strong').innerText(),'Green');
  await tap('copy-reply');
  assert.deepEqual((await calls()).copied,['**Green**.']);
  await tap('new-message');
  assert.equal(await draft.inputValue(),'');
  await draft.fill('Next');
  await tap('review');
  await tap('include');
  await tap('stream');
  await tap('send');
  await id('partial').filter({hasText:'Café'}).waitFor();
  await page.evaluate(()=>window.finishStream());
  await id('reply').filter({hasText:'Café!'}).waitFor();
  const body=(await calls()).writes[1];
  assert.deepEqual(body,{model:'sample',messages:[{role:'user',content:'Tea?'},{role:'assistant',content:'**Green**.'},
    {role:'user',content:'Next'}],stream:true});
  await capture();
  await tap('older');
  assert.equal(await id('reply').innerText(),'**Green**.');
  await tap('latest');
  await tap('export-chat');
  await tap('save-chat');
  await waitForSave(page,1);
  await tap('export-format');
  await tap('save-markdown');
  await waitForSave(page,2);
  const {saved}=await calls();
  assert.equal(saved[0][0],'Conversation.json');
  assert.equal(JSON.parse(saved[0][1]).messages.at(-1).content,'Café!');
  assert.equal(saved[1][0],'Conversation.md');
  assert(saved[1][1].includes('## Assistant'));
  await tap('cancel-export');
  await tap('new-message');
  await draft.fill('Stop');
  await tap('review');
  await tap('send');
  await tap('stop');
  await page.waitForFunction(()=>window.testChat.cancelled);
  const blocked=await page.evaluate(()=>!dispatchEvent(new Event('beforeunload',{cancelable:true})));
  assert(blocked);
  await id('decision').waitFor();
  assert(await focused('stay'));
  await tap('stay');
  assert(await focused('draft'));
}

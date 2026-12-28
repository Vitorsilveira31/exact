import {expect,test} from 'bun:test';
import {mkdtempSync,readFileSync,rmSync,writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {staticPublication} from '../serve/static-publication.mjs';
import {until,webPublisher} from './support/browser.mjs';

const cli=webPublisher(process.env.EXACT_WEB_PUBLISHER);

for(const mode of ['direct','forwarded','siblings','guarded','branches','routed','shell'])test('live Markdown follows keyed resource rows, '+mode,async()=>{
  const forwarded=mode==='forwarded';
  const routed=mode==='routed'||mode==='shell';
  const stateful=mode==='guarded';
  const branches=mode==='branches';
  const guarded=routed||stateful||branches;
  const siblings=mode==='siblings';
  const row=branches?`if e.assistant:
          text e.text markup="markdown" testId=e.id
        else:
          button "Review" press=choose(e.id)
          for f in e.files key=f.id:
            text f.name
        if !e.assistant:
          text e.text`:guarded?`column gap=4 padding=2:
          text e.id
          if e.assistant:
            text e.text markup="markdown" testId=e.id
          else:
            text e.text
          button "Review" press=choose(e.id)${stateful?`
          button (selected == e.id ? "Hide code" : "Show code") press=choose(e.id) aria-expanded=(selected == e.id)
          button "Undo" disabled=(selected == e.id) press=choose(e.id)`:''}`:siblings?`text e.id
        text e.text markup="markdown" testId="reply"
        text "**plain**"
        for f in e.files key=f.id:
          text f.name`:'text e.text markup="markdown" testId="reply"';
  const app=mkdtempSync(join(tmpdir(),'exact-live-transcript-'));
  const out=join(app,'site');
  let browser;
  try{
    const config={app:{id:'dev.exact.transcript',name:'Transcript'},name:'Transcript',host:{web:{}}};
    if(mode==='shell')config.web_routes={client_shell:true};
    const source=`${routed?'routes nav:\n  home "/"\n\n':''}type File = { id: string, name: string }
type Message = { id: string, text: string, assistant: bool, files: File[] }
type Reply = { entries: Message[] }

component App:
  state query = "Hello"
  ${guarded?`state selected = ""
  action choose(id: string):
    selected = id
  state ready = false
  action start:
    ready = true
  action hide:
    query = "hide"
  `:''}resource reply = chat(query)${guarded?' when ready':''} as shape Reply else empty()
  action change:
    query = "World"
  action reorder:
    query = "swap"
  action remove:
    query = "remove"
  action unformatted:
    query = "literal"
  view:
    column:
      ${guarded?`text selected testId="selected"
      button "Start" press=start
      button "Hide" press=hide
      `:''}button "Change" press=change
      button "Swap" press=reorder
      button "Remove" press=remove
      button "Literal" press=unformatted
      ${forwarded?`Transcript(entries=reply.entries)

component Transcript:
  props:
    entries: Message[]
  view:
    column:
      `:''}for e in ${forwarded?'entries':'reply.entries'} key=e.id:
        ${row}
`;
    writeFileSync(join(app,'app.ts'),`export function chat(query: string) {
  const first = {id:"a",name:"**file-A**"};
  const other = {id:"b",name:"**file-B**"};
  const one = {id:"one",files:query === "Hello" ? [first,other] : [other,first],assistant:query!=="hide",text:query === "literal" ? "[inert](https://example.org)" :
    query === "Hello" ? "**Hello**" : "**World**"};
  const two = {id:"two",files:[{id:"a",name:"**file-C**"}],assistant:true,text:"*café*"};
  const entries=query === "swap" ? [two,one] :
    query === "remove" || query === "literal" ? [one] : [one,two];
  ${branches?`const a={id:"a",files:[first],assistant:false,text:"**A**"};
  const b={id:"b",files:[other],assistant:false,text:"**B**"};
  return {entries:query === "swap" ? [b,...entries,a] : [...entries,a,b]};`:'return {entries};'}
}`);
    writeFileSync(join(app,'app.contract'),source);
    const check=()=>Bun.spawnSync([cli,'check','web','app.contract','--json'],{cwd:app});
    writeFileSync(join(app,'app.json'),JSON.stringify(config));
    const rejected=check();
    expect(rejected.exitCode).toBe(1);
    expect(rejected.stdout.toString()).toContain(forwarded?'component property':guarded||siblings?'second node':'not baked');
    writeFileSync(join(app,'app.json'),JSON.stringify({...config,web_live_markdown:true}));
    if(siblings||branches){
      const sibling=siblings?'text "**plain**"':'button "Review" press=choose(e.id)';
      for(const extra of ['text e.text markup="markdown"','button "Change" press=change']){
        writeFileSync(join(app,'app.contract'),source.replace(sibling,extra));
        const invalid=check();
        expect(invalid.exitCode).toBe(1);
        expect(invalid.stdout.toString()).toContain('row has a second node');
      }
    }
    if(siblings){
      for(const invalid of [
        source.replace('key=f.id','key=e.id'),
        source.replace('text f.name','button "Open" press=change'),
        source.replace('text f.name','text f.name markup="markdown"'),
      ]){
        writeFileSync(join(app,'app.contract'),invalid);
        const refusal=check();
        expect(refusal.exitCode).toBe(1);
        expect(refusal.stdout.toString()).toContain('Row Markdown');
      }
    }
    const computed=source.replace('reply.entries','reply.entries.filter(e => e.id != "")');
    writeFileSync(join(app,'app.contract'),computed);
    expect(check().stdout.toString()).toContain('Row Markdown list');
    writeFileSync(join(app,'app.contract'),source);
    const checked=check();
    expect(checked.exitCode,checked.stdout.toString().slice(0,900)).toBe(0);
    const built=Bun.spawnSync([cli,'--static-web','build',app,'--out',out,'--json']);
    expect(built.exitCode,built.stdout.toString().slice(0,900)).toBe(0);
    writeFileSync(out+'.json',built.stdout);
    const serve=staticPublication(out);
    if(routed)expect((await serve('/')).found.policy).toContain("'wasm-unsafe-eval'");
    browser=await suiteBrowser();
    const page=await browser.newPage();
    page.setDefaultTimeout(4000);
    const errors=[];
    page.on('pageerror',error=>errors.push(error.message));
    await page.route('https://transcript.example/**',async route=>{
      const {found}=await serve(new URL(route.request().url()).pathname);
      if(!found)return route.abort();
      const headers={'Content-Type':found.policy?'text/html; charset=utf-8':'text/javascript'};
      if(found.policy)headers['Content-Security-Policy']=found.policy;
      await route.fulfill({body:found.body,headers});
    });
    await page.addInitScript(()=>{
      const original=WebAssembly.instantiate.bind(WebAssembly);
      const ready=new Promise(resolve=>globalThis.loadReader=resolve);
      globalThis.parses=0;
      WebAssembly.instantiate=async(...args)=>{
        await ready;
        const {instance}=await original(...args);
        const reader=instance.exports;
        return {instance:{exports:{...reader,parse(){parses++;return reader.parse();}}}};
      };
    });
    const rows=page.getByTestId(guarded?/^(one|two)$/: 'reply');
    const show=async(texts,n)=>{
      await until(async()=>JSON.stringify(await rows.allTextContents())===JSON.stringify(texts),
        'replies '+texts);
      expect(await page.evaluate(()=>parses)).toBe(n);
      if(siblings)expect(await page.getByText('**plain**',{exact:true}).count()).toBe(texts.length);
    };
    const click=name=>page.getByRole('button',{name,exact:true}).click();
    await page.goto('https://transcript.example/');
    if(guarded){
      await show([],0);
      await click('Start');
    }
    await show(['**Hello**','*café*'],0);
    await page.evaluate(()=>loadReader());
    const reviewFirst=async id=>{
      await page.getByRole('button',{name:'Review'}).first().click();
      await until(async()=>await page.getByTestId('selected').textContent()===id,'selected '+id);
    };
    await show(['Hello','café'],2);
    const files=page.getByText(/^\*\*file-/);
    const checkFiles=async order=>{
      expect(await files.allTextContents()).toEqual([...order].map(id=>'**file-'+id+'**'));
    };
    if(siblings)await checkFiles('ABC');
    if(branches){
      await checkFiles('AB');
      expect(await page.getByRole('button',{name:'Review'}).count()).toBe(2);
      expect(await page.getByText('**A**',{exact:true}).count()).toBe(1);
    }
    const toggles=page.getByRole('button',{name:/^(Show code|Hide code)$/});
    const undo=page.getByRole('button',{name:'Undo'});
    const checkSelection=async index=>{
      expect(await toggles.allTextContents()).toEqual(index===0?['Hide code','Show code']:['Show code','Hide code']);
      for(const i of [0,1]){
        expect(await toggles.nth(i).getAttribute('aria-expanded')).toBe(String(i===index));
        expect(await undo.nth(i).isDisabled()).toBe(i===index);
      }
    };
    if(stateful){
      await toggles.first().click();
      await until(async()=>await page.getByTestId('selected').textContent()==='one','selected one');
      await checkSelection(0);
    }else if(guarded)await reviewFirst(branches?'a':'one');
    const first=await rows.first().elementHandle();
    expect(await first.evaluate(el=>Number(getComputedStyle(el.firstElementChild).fontWeight))).toBeGreaterThan(500);
    await click('Change');
    await show(['World','café'],3);
    if(siblings)await checkFiles('BAC');
    await click('Swap');
    await show(['café','World'],3);
    if(siblings)await checkFiles('CBA');
    if(branches)await checkFiles('BA');
    if(stateful)await checkSelection(1);
    if(guarded)await reviewFirst(branches?'b':'two');
    if(stateful)await checkSelection(0);
    expect(await rows.last().evaluate((el,prior)=>el===prior,first)).toBe(true);
    await click('Remove');
    await show(['World'],3);
    if(siblings)await checkFiles('BA');
    await click('Literal');
    await show(['[inert](https://example.org)'],4);
    expect(await rows.locator('span,a,img').count()).toBe(0);
    await click('Change');
    await show(['World','café'],6);
    if(guarded){
      await click('Hide');
      await show(['café'],6);
      expect(await page.getByText('**World**',{exact:true}).count()).toBe(1);
      expect(await page.getByTestId('one').count()).toBe(0);
      if(branches){
        await checkFiles('BAAB');
        await reviewFirst('one');
      }
      await click('Change');
      await show(['World','café'],7);
      expect(await page.getByText('**World**',{exact:true}).count()).toBe(0);
    }
    expect(errors).toEqual([]);
  }finally{
    await browser?.close();
    rmSync(app,{recursive:true,force:true});
  }
},30000);

for (const shell of [true, false]) test('a late transcript cannot replace the active visit across Back and Forward, shell=' + shell, async () => {
  const app = mkdtempSync(join(tmpdir(), 'exact-routed-visits-'));
  const out = join(app, 'site');
  let browser;
  const held = Promise.withResolvers();
  try {
    const config = JSON.parse(readFileSync('apps/hello/app.json', 'utf8'));
    writeFileSync(join(app, 'app.json'), JSON.stringify({...config, web_live_markdown: true, ...(shell ? {web_routes: {client_shell: true}} : {})}));
    writeFileSync(join(app, 'app.contract'), `routes nav:
  home "/"
    detail "/other"
type Message = { id: string, text: string }
type Feed = { entries: Message[] }
source feed(room: string) -> Feed:
  origin serving
  url "/feed/{room}"
  method "GET"
component App:
  resource replies = feed(top(nav).name) as shape Feed else empty()
  action visit:
    nav = push(nav, "/other")
  view:
    main:
      button "Visit" press=visit
      text top(nav).name testId="room"
      for entry in replies.entries key=entry.id:
        text entry.text markup="markdown" testId="reply"
`);
    const result = Bun.spawnSync([cli, '--static-web', 'build', '.', '--out', out, '--json'], {cwd:app});
    expect(result.exitCode, result.stdout.toString().slice(0, 1200)).toBe(0);
    writeFileSync(out + '.json', result.stdout);
    const serve = staticPublication(out);
    browser = await suiteBrowser();
    const page = await browser.newPage();
    page.setDefaultTimeout(4500);
    const errors = [];
    page.on('pageerror', e => errors.push(e.message));
    let first = true;
    const started = Promise.withResolvers();
    const finished = Promise.withResolvers();
    await page.route('https://transcript.example/**', async route => {
      const path = new URL(route.request().url()).pathname;
      if (path.startsWith('/feed/')) {
        const delay = path === '/feed/home' && first;
        if (delay) {
          first = false;
          started.resolve();
          await held.promise;
        }
        const text = delay ? 'stale' : path.slice('/feed/'.length);
        try {
          await route.fulfill({json:{entries:[{id:'same',text:'**' + text + '**'}]}});
        } finally {
          if (delay) finished.resolve();
        }
        return;
      }
      const {found} = await serve(path);
      if (!found) return route.abort();
      const headers = {'Content-Type':found.policy?'text/html; charset=utf-8':'text/javascript'};
      if (found.policy) headers['Content-Security-Policy'] = found.policy;
      await route.fulfill({body:found.body,headers});
    });
    await page.goto('https://transcript.example/');
    await started.promise;
    const show = async (name, path) => {
      await page.waitForURL('https://transcript.example' + path);
      await page.getByTestId('reply').locator('span').filter({hasText:name}).first().waitFor();
      expect(await page.getByTestId('room').textContent()).toBe(name);
      expect(await page.getByTestId('reply').allTextContents()).toEqual([name]);
    };
    await page.getByRole('button',{name:'Visit'}).click();
    await show('detail','/other');
    held.resolve();
    await finished.promise;
    await show('detail','/other');
    await page.goBack();
    await show('home','/');
    await page.goForward();
    await show('detail','/other');
    expect(errors).toEqual([]);
  } finally {
    held.resolve();
    await browser?.close();
    rmSync(app,{recursive:true,force:true});
  }
},30000);

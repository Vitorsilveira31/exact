import {expect, test} from 'bun:test';
import {mkdirSync, mkdtempSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {staticPublication} from '../serve/static-publication.mjs';
import {webPublisher} from './support/browser.mjs';

const cli=webPublisher(process.env.EXACT_WEB_PUBLISHER);

const types=`type Day = { title: string }
`;
const http=`source loadDay(account: string, date: number) -> Day:
  url "https://diary.example/{account}/{date}"
`;
const save=`source saveDay(date: number) -> Day:
  url "https://diary.example/save/{date}"
  method "POST"
  body json
`;
const list='near = loadDay(account, d) for d in [date - 1, date + 1] key=`${account}:${d}`';
const app=({near=list,extra='',more=''}={})=>`component App:
  state account = "a"
  state date = 2
  resource ${near} as shape Day
  resource selected = loadDay(account, date) as shape Day
${extra}  action forward:
    date = date + 1
  action switch:
    account = "b"
  view:
    column:
      text \`\${current(selected) ? selected.title : "Loading"} \${pending(selected) ? "asking" : "settled"}\` testId="day"
      text ${near===list?'`${near.map(d => d.title).join(",")}`':'near.title'} testId="near"
      button "Forward" press=forward
      button "Switch" press=switch
${more}`;
const write=`  mutation saved as shape Day refreshes selected
  action save:
    send saved = saveDay(date)
`;
const paged={
  sources:`type Page = { items: string[20], next: string? }
source notes(after: string) -> Page:
  url "https://diary.example/notes?after={after}"
`,
  extra:`  resource log = notes(cursor ?? "")
    pages cursor: string
    next page => page.next
    limit 2
`,
};
const single='near = loadDay(account, date + 1)';
const apps={
  list:{contract:types+http+save+app({extra:write,more:'      button "Save" press=save\n'})},
  // The page can update the text of these rows without the rows.
  rows:{contract:types+http+app({near:single,extra:`  state draft = "x"
  action edit(text: string):
    draft = text
`,more:`      input value=draft input=edit aria-label="Draft"
      for name in ["one", "two"] key=name:
        row:
          text draft
          Counter()
component Counter():
  state seen = 0
  action look:
    seen = seen + 1
  view:
    button seen.toString() press=look
`})},
  routed:{contract:`${types}${http}routes nav:\n  home "/"\n  other "/other"\n${app({near:single})}`},
  paged:{contract:types+http+paged.sources+app({near:single,extra:paged.extra,more:'      text log.length.toString()\n'})},
};

// The function answers after a hundred turns of the microtask queue, so the page paints first.
const module={contract:types+app(),ts:`export async function loadDay(account:string,date:number){
  for(let i=0;i<100;i++)await null;
  return {title:account+date};
}
`};

/** Publish an app and drive it. `held` keeps the requests that no step has answered. */
async function diary({contract,ts},run){
  const root=mkdtempSync(join(tmpdir(),'exact-shared-answers-')),out=join(root,'site');
  let browser,server;
  try{
    mkdirSync(join(root,'app'));
    writeFileSync(join(root,'app/app.contract'),contract);
    if(ts)writeFileSync(join(root,'app/app.ts'),ts);
    writeFileSync(join(root,'app/app.json'),'{"name":"Diary","app":{"id":"dev.exact.diary","name":"Diary"},"grants":["net.fetch https://diary.example"]}');
    const built=Bun.spawnSync([cli,'--static-web','build',join(root,'app'),'--out',out,'--json']);
    expect(built.exitCode,built.stdout.toString().slice(0,1300)).toBe(0);
    writeFileSync(out+'.json',built.stdout);
    const serve=staticPublication(out);
    server=Bun.serve({hostname:'127.0.0.1',port:0,fetch:async req=>{
      const {pathname}=new URL(req.url),{found}=await serve(pathname);
      const type=pathname.endsWith('.mjs')?'text/javascript':found?.type??'text/html; charset=utf-8';
      return found?new Response(found.body,{headers:{'Content-Type':type}}):new Response('',{status:404});
    }});
    browser=await suiteBrowser();
    const page=await browser.newPage(),held=[],errors=[];
    page.on('pageerror',error=>errors.push(error.message));
    page.setDefaultTimeout(4000);
    const headers={'Access-Control-Allow-Origin':'*','Access-Control-Allow-Headers':'*'};
    await page.route('https://diary.example/**',route=>{
      if(route.request().method()==='OPTIONS')return route.fulfill({status:204,headers});
      held.push({path:new URL(route.request().url()).pathname,route});
    });
    const answer=async(path,title)=>{
      while(!held.some(h=>h.path===path))await page.waitForTimeout(5);
      const index=held.findLastIndex(h=>h.path===path),[{route}]=held.splice(index,1);
      await route.fulfill({headers,contentType:'application/json',body:JSON.stringify({title})});
    };
    const day=text=>page.waitForFunction(text=>document.querySelector('[data-testid=day]')?.textContent===text,text)
      .catch(async()=>expect(await page.getByTestId('day').textContent()).toBe(text));
    // Every text that the day shows from here on, the first scene of each turn included.
    const watch=()=>page.evaluate(()=>{
      const node=document.querySelector('[data-testid=day]');
      window.shown=[];
      new MutationObserver(()=>window.shown.push(node.textContent)).observe(node,{subtree:true,childList:true,characterData:true});
    });
    const click=label=>page.getByRole('button',{name:label,exact:true}).click();
    await page.goto(server.url.href,{waitUntil:'domcontentloaded'});
    await run({page,held,answer,day,watch,click,shown:()=>page.evaluate(()=>window.shown)});
    expect(errors).toEqual([]);
  }finally{
    await browser?.close();
    server?.stop(true);
    rmSync(root,{recursive:true,force:true});
  }
}

for(const [name,source] of Object.entries(apps))test(`a neighbour keeps its answer as the selected day: ${name}`,()=>
  diary(source,async({page,held,answer,day,watch,click,shown})=>{
    await answer('/a/3','Wed');
    await answer('/a/2','Tue');
    await day('Tue settled');
    await page.waitForFunction(()=>document.querySelector('[data-testid=near]').textContent.includes('Wed'));
    await watch();
    held.length=0;
    await click('Forward');
    await day('Wed asking');
    await answer('/a/3','Wednesday');
    await day('Wednesday settled');
    expect(await shown()).toEqual(['Wed asking','Wednesday settled']);
    // The other account has the same dates and none of the answers.
    await click('Switch');
    await day('Loading asking');
    expect(await page.getByTestId('near').textContent()).not.toContain('Tue');
    await answer('/b/3','Other');
    await day('Other settled');
    expect((await shown()).slice(2)).toEqual(['Loading asking','Other settled']);
  }),30000);

test('a neighbour keeps its answer as the selected day: app.ts',()=>
  diary(module,async({day,watch,click,shown})=>{
    await day('a2 settled');
    await watch();
    await click('Forward');
    await day('a3 settled');
    expect(await shown()).toEqual(['a3 asking','a3 settled']);
    await click('Switch');
    await day('b3 settled');
    expect((await shown()).slice(2)).toEqual(['Loading asking','b3 settled']);
  }),30000);

for(const [name,guard] of [['',''],[' beside a guard','\n    when date > 0 else redirect home']])
  test(`a reset of the router ends the trade of answers${name}`,()=>
    diary({contract:`${types}${http}routes nav:\n  home "/"\n  login "/login"${guard}\n`+app({near:single,extra:`  action leave:
    nav = reset(nav, "/login")
  action moveOut:
    date = date + 1
    nav = reset(nav, "/login")
`,more:'      button "Leave" press=leave\n      button "Move out" press=moveOut\n'})},async({page,answer,day,watch,click,shown})=>{
      const near=text=>page.waitForFunction(text=>document.querySelector('[data-testid=near]').textContent===text,text);
      await answer('/a/3','Wed');
      await answer('/a/2','Tue');
      await day('Tue settled');
      await near('Wed');
      await watch();
      await click('Leave');
      await click('Forward');
      await day('Loading asking');
      await answer('/a/4','Thu');
      await near('Thu');
      // An answer to a request after the reset is taken again, until the next reset.
      await click('Forward');
      await day('Thu asking');
      await answer('/a/5','Fri');
      await near('Fri');
      await click('Move out');
      await day('Loading asking');
      expect(await shown()).toEqual(['Loading asking','Thu asking','Loading asking']);
    }),30000);

test('a write asks again while a taken answer shows',()=>
  diary(apps.list,async({page,held,answer,day,click})=>{
    await answer('/a/3','Wed');
    await answer('/a/2','Tue');
    await day('Tue settled');
    await page.waitForFunction(()=>document.querySelector('[data-testid=near]').textContent.includes('Wed'));
    held.length=0;
    await click('Forward');
    await day('Wed asking');
    // The write replaces this request, so its reply no longer counts.
    while(!held.some(h=>h.path==='/a/3'))await page.waitForTimeout(5);
    held.length=0;
    await click('Save');
    await answer('/save/3','');
    await day('Wed asking');
    await answer('/a/3','Saved');
    await day('Saved settled');
  }),30000);

// Such a page adopts its published rows without saving them first. Its rows keep no arguments.
const adopted={contract:`${types}${http}source loadProfile() -> Day:
  url "https://diary.example/profile"
component App:
  state open = false
  resource first = loadDay("a", 1) as shape Day
  resource second = loadDay("a", 1) when open as shape Day
  resource profile = loadProfile() as shape Day
  action show:
    open = true
  view:
    column:
      text \`\${current(profile) ? "Hello " + profile.title : "Loading"} \${pending(profile) ? "asking" : "settled"}\` testId="day"
      text first.title testId="first"
      text second.title testId="second"
      if current(profile):
        text "Profile" testId="profile"
      button "Show" press=show
${Array.from({length:50},(_,i)=>`      text "Line ${i}"\n`).join('')}`};

test('a read without another of its function is not current before its first answer',()=>
  diary(adopted,async({page,answer,day,click})=>{
    const profile=page.getByTestId('profile');
    await answer('/a/1','Mon');
    await page.waitForFunction(()=>document.querySelector('[data-testid=first]').textContent==='Mon');
    await day('Loading asking');
    expect(await profile.count()).toBe(0);
    await click('Show');
    await page.waitForFunction(()=>document.querySelector('[data-testid=second]').textContent==='Mon');
    await day('Loading asking');
    expect(await profile.count()).toBe(0);
    await answer('/profile','Ada');
    await day('Hello Ada settled');
    expect(await profile.count()).toBe(1);
  }),30000);

import {expect, test} from 'bun:test';
import {mkdtempSync, readFileSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {until, webPublisher} from './support/browser.mjs';
import {site} from './adoption/sites.mjs';

const cli=webPublisher(process.env.EXACT_WEB_PUBLISHER);
const engines=['chromium',...(process.platform==='darwin'?['webkit','firefox']:[])];

import {gridSelection} from './markdown-grid-selection.mjs';
gridSelection(engines, cli);

test('a preview selection cannot carry a credential into a route',()=>{
  const app=mkdtempSync(join(tmpdir(),'exact-selection-route-'));
  try{
    writeFileSync(join(app,'app.json'),JSON.stringify({name:'Review',app:{name:'Review',id:'dev.exact.review'},
      data:['markdown-source']}));
    writeFileSync(join(app,'app.contract'),`
routes nav:
  home "/":
    item "/items/:id"
component App:
  state draft = ""
  action edit(value: string):
    draft = value
  action pick(s: Selection):
    nav = push(nav, path("item", s.text))
  view:
    column:
      text top(nav).url
      input type="password" input=edit aria-label="Credential"
      column data-markdown-source=draft selectionchange=pick:
        text draft
`);
    const built=Bun.spawnSync([cli,'--static-web','build',app,'--out',join(app,'site'),'--json']);
    expect(JSON.parse(built.stdout).findings.map(d=>d.id)).toContain('web.credential-in-address');
  }finally{
    rmSync(app,{recursive:true,force:true});
  }
});

test.each(engines)('%s: preview ranges follow the rendered paragraphs and skip unrelated readers',async engine=>{
  const app=mkdtempSync(join(tmpdir(),'exact-selection-parts-')),out=join(app,'site');
  const lines='🌊 first\r\n  second\n\n> third\n> fourth\n\n- fifth\n  sixth';
  const wrapped='- first\r\n  seventh';
  const literal=text=>JSON.stringify(text).replaceAll('\\r','\\u000d');
  let browser;
  try{
    writeFileSync(join(app,'app.json'),JSON.stringify({name:'Review',app:{name:'Review',id:'dev.exact.review'},
      data:['markdown-source'],web_live_markdown:true}));
    writeFileSync(join(app,'app.contract'),`
component App:
  state first = "**hello**"
  state last = "tail"
  state wrapped = ${literal(wrapped)}
  state quote = ""
  state count = 0
  action pick(s: Selection):
    quote = s.start.toString() + "/" + s.end.toString() + " " + s.text
    count = count + 1
  action change:
    last = "different"
    wrapped = "- changed"
  action changeFirst:
    first = "__hello__"
  view:
    column user-select="text":
      text "Above" testId="above"
      column data-markdown-source="**hello**\\n- one\\n- two\\ntail" selectionchange=pick:
        text first markup="markdown" testId="first"
        text "- one\\n- two" markup="markdown" testId="list"
        text last testId="last"
      text "Below" testId="below"
      text first markup="markdown" testId="other"
      column data-markdown-source=(${literal(lines)} + "\\n\\n" + wrapped) selectionchange=pick testId="lines":
        text ${literal(lines)} markup="markdown"
        text wrapped markup="markdown"
      text quote testId="quote"
      text count.toString() testId="count"
      button "Change" press=change
      button "First" press=changeFirst
`);
    const built=Bun.spawnSync([cli,'--static-web','build',app,'--out',out,'--json']);
    expect(built.exitCode,built.stdout.toString().slice(0,1200)).toBe(0);
    browser=await suiteBrowser(engine);
    const page=await browser.newPage();
    page.setDefaultTimeout(5000);
    await page.addInitScript(()=>{
      const instantiate=WebAssembly.instantiate;
      const ready=new Promise(resolve=>window.loadReader=resolve);
      window.sizes=[];
      WebAssembly.instantiate=async(...args)=>{
        await ready;
        const {instance}=await instantiate(...args),reader=instance.exports;
        return {instance:{exports:{...reader,parse(...args){
          const result=reader.parse(...args);
          sizes.push(reader.size());
          return result;
        }}}};
      };
    });
    const load=()=>page.goto('file://'+join(out,'index.html'));
    const select=(a,i,b,j)=>page.evaluate(([a,i,b,j])=>{
      const text=id=>document.createTreeWalker(document.querySelector('[data-testid='+id+']'+
        (id==='list'?' li:last-child':'')),NodeFilter.SHOW_TEXT).nextNode();
      return new Promise(resolve=>{
        document.addEventListener('selectionchange',()=>resolve(),{once:true});
        getSelection().setBaseAndExtent(text(a),i,text(b),j);
      });
    },[a,i,b,j]);
    const quote=()=>page.getByTestId('quote').textContent();
    const click=name=>page.getByRole('button',{name,exact:true}).evaluate(n=>n.click());
    await load();
    await select('list',0,'list',3);
    expect(await quote()).toBe('18/21 two');
    await select('first',3,'last',2);
    expect(await quote()).toBe('3/24 ello**\n- one\n- two\nta');
    await page.evaluate(()=>window.loadReader());
    await page.getByTestId('first').locator('span').waitFor();
    expect(await quote()).toBe('0/0 ');
    // Only the preview's copy of "hello" carries two UTF-16 offsets.
    expect(await page.evaluate(()=>sizes[0]-sizes[1])).toBe(8);
    expect(await page.getByTestId('other').evaluate(n=>n._ranges)).toBeUndefined();
    const count=()=>page.getByTestId('count').textContent();
    const cleared=await count();
    await select('last',1,'last',1);
    expect(await count()).toBe(cleared);
    await select('above',2,'last',2);
    expect(await quote()).toBe('0/24 **hello**\n- one\n- two\nta');
    await select('below',1,'first',2);
    expect(await quote()).toBe('4/26 llo**\n- one\n- two\ntail');
    await select('first',1,'first',3);
    await click('Change');
    expect(await quote()).toBe('0/0 ');
    await load();
    await page.evaluate(()=>window.loadReader());
    await page.getByTestId('first').locator('span').waitFor();
    await select('last',0,'last',2);
    expect(await quote()).toBe('22/24 ta');
    await click('First');
    expect(await quote()).toBe('0/0 ');
    const article=lines+'\n\n'+wrapped;
    const words=['second','third','fourth','fifth','sixth','seventh'];
    for(const [from,word] of [...words.map(w=>[w,w]),['sixth','seventh']]){
      await page.getByTestId('lines').evaluate((node,[from,to])=>{
        const text=document.createTreeWalker(node,NodeFilter.SHOW_TEXT);
        const runs=[];
        while(text.nextNode())runs.push(text.currentNode);
        const a=runs.find(t=>t.data.includes(from)),b=runs.find(t=>t.data.includes(to));
        const changed=new Promise(resolve=>document.addEventListener('selectionchange',()=>resolve(),{once:true}));
        getSelection().setBaseAndExtent(a,a.data.indexOf(from),b,b.data.indexOf(to)+to.length);
        return changed;
      },[from,word]);
      const start=article.indexOf(from),end=article.indexOf(word)+word.length;
      expect(await quote()).toBe(start+'/'+end+' '+article.slice(start,end));
    }
  }finally{
    await browser?.close();
    rmSync(app,{recursive:true,force:true});
  }
},30000);

// A page with a Markdown field ships the editor's reader in place of the preview's.
test.each(engines.flatMap(engine=>[[engine,'preview'],[engine,'editor']]))
('%s: a selection across character references keeps their source in the %s reader',async(engine,reader)=>{
  const app=mkdtempSync(join(tmpdir(),'exact-references-')),out=join(app,'site');
  const editor=reader==='editor';
  const source='Use &lt;b&gt;&nbsp;and\n&#x1F30A; [Q&amp;A](https://e.org/?a&amp;b) end';
  const live=source.replace(/\[(.*)\]\(.*\)/,'**$1**');
  let browser;
  try{
    writeFileSync(join(app,'app.json'),JSON.stringify({name:'Review',app:{name:'Review',id:'dev.exact.review'},
      data:['markdown-source','markdown-links'],web_live_markdown:true}));
    writeFileSync(join(app,'app.contract'),`
component App:
  state body = "loading"
  state quote = ""
  action pick(s: Selection):
    quote = s.start.toString() + "/" + s.end.toString() + " " + s.text
  action show:
    body = ${JSON.stringify(live)}
  view:
    column:
      column data-markdown-source=body selectionchange=pick testId="live":
        text body markup="markdown"
      column data-markdown-source=${JSON.stringify(source)} selectionchange=pick testId="fixed":
        text ${JSON.stringify(source)} markup="markdown"
      text ${JSON.stringify(source)} markup="markdown" testId="page"
${editor?`      textarea aria-label="Draft" markup="markdown" bind=body
      text body + " [Q&amp;A](https://e.org/?a&amp;b)" markup="markdown" data-markdown-links="true" testId="links"
`:''}      text quote testId="quote"
      button "Show" press=show
`);
    const built=Bun.spawnSync([cli,'--static-web','build',app,'--out',out,'--json']);
    expect(built.exitCode,built.stdout.toString().slice(0,1200)).toBe(0);
    browser=await suiteBrowser(engine);
    const page=await browser.newPage();
    page.setDefaultTimeout(5000);
    await page.goto('file://'+join(out,'index.html'));
    await page.getByRole('button',{name:'Show'}).click();
    await page.getByTestId('live').getByText('Use').waitFor();
    // Selects characters `a` to `b` of what the reader shows.
    const select=(id,a,b)=>page.getByTestId(id).evaluate(async(node,[a,b])=>{
      const runs=document.createTreeWalker(node,NodeFilter.SHOW_TEXT),range=document.createRange();
      const quote=document.querySelector('[data-testid=quote]');
      let at=0,from;
      for(let run;(run=runs.nextNode());at+=run.length){
        if(!from&&a<at+run.length)range.setStart(run,a-at),from=run;
        if(b<=at+run.length){range.setEnd(run,b-at);break;}
      }
      getSelection().removeAllRanges();
      await new Promise(requestAnimationFrame);
      const changed=new Promise(resolve=>document.addEventListener('selectionchange',()=>resolve(),{once:true}));
      getSelection().addRange(range);
      await changed;
      return [quote.textContent,getSelection().toString().replace('\n','')];
    },[a,b]);
    for(const [id,text] of [['live',live],['fixed',source]]){
      const shown=(await page.getByTestId(id).evaluate(n=>n.textContent)).replace('\n','');
      expect(shown).toBe('Use <b>\u00a0and🌊 Q&A end');
      // A live reader keeps the line break in its text.
      const lf=id==='live'?1:0;
      for(const [part,written] of [['<','&lt;'],['<b>','&lt;b&gt;'],['b>\u00a0an','b&gt;&nbsp;an'],
        ['🌊','&#x1F30A;'],['&','&amp;'],['end','end'],['Use <b>\u00a0and🌊','Use &lt;b&gt;&nbsp;and\n&#x1F30A;']]){
        const i=shown.indexOf(part),a=i+(i>10?lf:0),b=i+part.length+(i+part.length>11?lf:0);
        const from=text.indexOf(written),to=from+written.length;
        const [quote,copied]=await select(id,a,b);
        expect(quote,id+' '+part).toBe(from+'/'+to+' '+written);
        expect(copied.replace('\u00a0',' ')).toBe(part.replace('\u00a0',' '));
      }
      // Half of the character that a reference draws has no source.
      const wave=shown.indexOf('🌊')+lf;
      expect((await select(id,wave+1,wave+2))[0],id).toBe('0/0 ');
    }
    // A reader without source ranges makes one link of a label.
    const link=page.getByTestId('page').locator('a');
    expect(await link.count()).toBe(1);
    expect(await link.textContent()).toBe('Q&A');
    for(const id of editor?['page','links']:['page']){
      const target=page.getByTestId(id).locator('a').last();
      await page.context().route('https://e.org/**',route=>route.fulfill({body:'opened'}));
      const [opened]=await Promise.all([page.context().waitForEvent('page'),target.click()]);
      await opened.waitForURL('https://e.org/?a&b');
      await opened.close();
    }
  }finally{
    await browser?.close();
    rmSync(app,{recursive:true,force:true});
  }
},60000);

test.each(engines)('%s: Markdown block handle moves whole source ranges with one Undo',async engine=>{
  const app=mkdtempSync(join(tmpdir(),'exact-handles-')),out=join(app,'site');
  const title='# Weekly review',note='Two runs failed on Tuesday.',plan='Onboarding plan';
  const source=[title,note,plan].join('\n\n');
  let browser,server;
  try{
    writeFileSync(join(app,'app.json'),JSON.stringify({name:'Notes',app:{name:'Notes',id:'dev.exact.notes'}}));
    const file=join(app,'app.contract'),code=`component App:
  state body = ${JSON.stringify(source)}
  view:
    column:
      textarea aria-label="Draft" markup="markdown" bind=body width=420 height=224 overflow="auto" -exact-block-handles=true
      text body testId="out"
`;
    writeFileSync(file,code);
    const built=Bun.spawnSync([cli,'--static-web','build',app,'--out',out,'--json']);
    expect(built.exitCode,built.stdout.toString().slice(0,1200)).toBe(0);
    for(const host of ['android','linux','windows']){
      const check=Bun.spawnSync([cli,'check',host,'--json'],{cwd:app});
      expect(check.exitCode).toBe(1);
      expect(check.stdout.toString()).toContain('Remove `-exact-block-handles`');
    }
    server=site(out);
    browser=await suiteBrowser(engine);
    const page=await browser.newPage(),errors=[];
    page.on('pageerror',e=>errors.push(e.message));
    page.setDefaultTimeout(4000);
    await page.goto(server.url);
    const field=page.getByLabel('Draft'),button=page.getByRole('button',{name:'Move block',exact:true});
    const up=page.getByRole('menuitem',{name:'Move block up'}),down=page.getByRole('menuitem',{name:'Move block down'});
    const selected=()=>field.evaluate(n=>n.value.slice(n.selectionStart,n.selectionEnd));
    const model=()=>page.getByTestId('out').textContent();
    await field.getByText('Weekly review',{exact:true}).waitFor();
    await field.getByText(note,{exact:true}).hover();
    expect(await button.isVisible()).toBe(true);
    expect(await button.getAttribute('aria-expanded')).toBe('false');
    await field.focus();
    await field.evaluate(n=>n.setSelectionRange(0,0));
    await button.waitFor();
    expect(await button.getAttribute('aria-haspopup')).toBe('menu');
    expect(await field.locator('button').count()).toBe(0);
    await field.getByText(plan,{exact:true}).hover();
    await page.keyboard.press('Tab');
    await page.keyboard.press('Enter');
    expect(await up.isDisabled()).toBe(true);
    expect(await selected()).toBe(title);
    await page.keyboard.press('Escape');
    expect(await button.evaluate(n=>n===document.activeElement)).toBe(true);
    await page.evaluate(()=>window.addEventListener('keydown',e=>window.prevented=e.defaultPrevented,{once:true}));
    await page.keyboard.press('Escape');
    expect(await page.evaluate(()=>window.prevented)).toBe(false);
    // The field is the last control of the page.
    await page.keyboard.press('Tab');
    expect(await page.evaluate(()=>document.activeElement===document.body)).toBe(true);
    await page.keyboard.press('Tab');
    expect(await field.evaluate(n=>n===document.activeElement)).toBe(true);
    const hover=async offset=>{
      const [x,y]=await field.evaluate((n,i)=>{
        const rect=n.createValueRange(i,i+1).getBoundingClientRect();
        return [rect.left+1,rect.top+rect.height/2];
      },offset);
      await page.mouse.move(x,y);
      return y;
    };
    await field.evaluate(n=>n.dir='rtl');
    await hover(source.indexOf(note));
    expect((await button.boundingBox()).x).toBeGreaterThan(380);
    await field.evaluate(n=>n.dir='ltr');
    await button.click();
    expect(await selected()).toBe(note);
    for(const [key,item] of [['ArrowDown',down],['ArrowUp',up],['End',down],['Home',up]]){
      await page.keyboard.press(key);
      expect(await item.evaluate(n=>n===document.activeElement),key).toBe(true);
    }
    await page.keyboard.press('Enter');
    expect(await model()).toBe([note,title,plan].join('\n\n'));
    expect(await page.getByRole('status').textContent()).toBe('Moved above Weekly review');
    await page.keyboard.press('ControlOrMeta+z');
    expect(await model()).toBe(source);
    const drag=async cancel=>{
      const y=await hover(source.indexOf(plan));
      const handle=await button.boundingBox();
      expect(Math.abs(handle.y+handle.height/2-y)).toBeLessThan(3);
      const gap=await field.evaluate((n,i)=>n.createValueRange(i,i+1).getBoundingClientRect().top-6,source.indexOf(note));
      await page.mouse.move(handle.x+10,handle.y+10);
      await page.mouse.down();
      await page.mouse.move(cancel==='outside'?490:80,gap,{steps:5});
      if(!cancel){
        const lift=page.locator(':popover-open [aria-hidden=true]').filter({hasText:plan});
        expect((await lift.boundingBox()).x).toBeGreaterThan(80);
        const line=page.locator(':popover-open [aria-hidden=true]:empty');
        expect(Math.abs((await line.boundingBox()).y-gap)).toBeLessThan(8);
      }
      if(cancel==='escape')await page.keyboard.press('Escape');
      await page.mouse.up();
    };
    await field.evaluate(n=>{
      n.edits=0;
      n.addEventListener('input',()=>n.edits++);
    });
    for(const cancel of ['escape','outside']){
      await drag(cancel);
      expect(await model()).toBe(source);
      expect(await field.evaluate(n=>n.edits)).toBe(0);
    }
    await drag();
    expect(await model()).toBe([title,plan,note].join('\n\n'));
    expect(await field.evaluate(n=>n.edits)).toBe(1);
    expect(await selected()).toBe(plan);
    await page.keyboard.press('Tab');
    await page.keyboard.press('Enter');
    expect(await up.isVisible()).toBe(true);
    await button.click();
    expect(await button.getAttribute('aria-expanded')).toBe('false');
    await field.focus();
    await page.keyboard.press('ControlOrMeta+z');
    expect(await model()).toBe(source);
    await hover(3);
    // Undo can report its restored selection after the next pointer movement.
    await field.dispatchEvent('selectionchange');
    await button.click();
    expect(await selected()).toBe(title);
    await down.click();
    expect(await model()).toBe([note,title,plan].join('\n\n'));
    await page.keyboard.press('ControlOrMeta+z');
    expect(await model()).toBe(source);
    await field.dispatchEvent('compositionstart',{data:'あ'});
    await hover(source.indexOf(plan));
    expect(await button.isVisible()).toBe(false);
    await field.dispatchEvent('compositionend',{data:''});
    expect(await model()).toBe(source);
    const paste=async text=>{
      await field.evaluate((n,s)=>{
        n.select();
        const clipboardData=new DataTransfer();
        clipboardData.setData('text/plain',s);
        const paste=new ClipboardEvent('paste',{bubbles:true,cancelable:true});
        // Firefox empties the data that a script gives to the constructor.
        Object.defineProperty(paste,'clipboardData',{value:clipboardData});
        n.dispatchEvent(paste);
      },text);
    };
    for(const block of ['- one\n- two','> first\n> second','```\ncode\n```']){
      await paste(title+'\n\n'+block);
      await hover(title.length+2+block.indexOf('\n')+1);
      await button.click();
      expect(await selected()).toBe(block);
      expect(await down.isDisabled()).toBe(true);
      await up.click();
      expect(await model()).toBe(block+'\n\n'+title);
      await page.keyboard.press('ControlOrMeta+z');
      expect(await model()).toBe(title+'\n\n'+block);
    }
    const rows=[title,...Array.from({length:18},(_,i)=>'Entry '+i)];
    await paste(rows.join('\n\n'));
    await field.evaluate(n=>{n.scrollTop=0;n.setSelectionRange(0,0)});
    await button.waitFor();
    const scrollTo=y=>field.evaluate((n,y)=>new Promise(resolve=>{
      n.addEventListener('scroll',()=>resolve(),{once:true});
      n.scrollTop=y;
    }),y);
    await scrollTo(300);
    expect(await button.isVisible()).toBe(false);
    await scrollTo(0);
    expect(await button.isVisible()).toBe(true);
    await button.hover();
    await page.mouse.down();
    for(const y of [220,4,220]){
      await page.mouse.move(70,y);
      await page.waitForFunction(top=>{
        const n=document.querySelector('[aria-label=Draft]');
        return top?n.scrollTop===0:n.scrollTop+n.clientHeight>=n.scrollHeight;
      },y===4);
    }
    await page.mouse.up();
    expect(await model()).toBe([...rows.slice(1),title].join('\n\n'));
    await page.keyboard.press('ControlOrMeta+z');
    expect(await model()).toBe(rows.join('\n\n'));
    // The other engines' drivers send taps without the selection they make.
    if(engine==='chromium'){
      const mobile=await browser.newPage({isMobile:true,hasTouch:true});
      await mobile.goto(server.url);
      const draft=mobile.getByLabel('Draft');
      await draft.getByText('Weekly review',{exact:true}).waitFor();
      const [x,y]=await draft.evaluate(n=>{
        const box=n.createValueRange(3,4).getBoundingClientRect();
        return [box.left+1,box.top+4];
      });
      await mobile.touchscreen.tap(x,y);
      await mobile.touchscreen.tap(x,y);
      expect(await mobile.evaluate(()=>getSelection().toString())).toBe('Weekly');
      expect(await mobile.getByRole('button',{name:'Move block'}).count()).toBe(0);
      expect(await draft.evaluate(n=>n.value)).toBe(source);
    }
    expect(errors).toEqual([]);
  }finally{
    server?.close();
    await browser?.close();
    rmSync(app,{recursive:true,force:true});
  }
},30000);

test.each(engines)('%s: a release page adopts Markdown handles with static, responsive and live padding',async engine=>{
  const app=mkdtempSync(join(tmpdir(),'exact-gutter-')),out=join(app,'site');
  let browser,server;
  try{
    writeFileSync(join(app,'app.json'),JSON.stringify({name:'Notes',app:{name:'Notes',id:'dev.exact.notes'}}));
    const draft='markup="markdown" bind=body -exact-block-handles=true';
    writeFileSync(join(app,'app.contract'),`type VP = { width: number, pointer: string }
component App:
  resource vp = exactViewport() as shape VP
  state body = "# Weekly review\\nOnboarding plan"
  state inset = 7
  action widen:
    inset = 37
  state visits = 0
  action visit:
    visits = visits + 1
  action leave(key: string):
    if key == "Escape":
      blur()
  action indent(key: string):
    if key == "Tab":
      preventDefault()
  view:
    column:
      textarea aria-label="Draft" ${draft} padding=36
      textarea aria-label="Notes" ${draft} padding-left=8 padding-right=40
      textarea aria-label="Plan" ${draft} padding-inline-start=6
      textarea aria-label="Locked" ${draft} readonly=true
      textarea aria-label="Disabled" ${draft} disabled=true
      textarea aria-label="Limited" ${draft} padding-left=(vp.width >= 600 ? 16 : 42) maxlength=31 focus=visit keydown=leave
      textarea aria-label="Pointer" ${draft} padding-inline-start=(vp.pointer == "coarse" ? 48 : 12)
      textarea aria-label="Live" ${draft} padding-right=(inset + 1) keydown=indent
      button "Widen" press=widen
      text visits.toString() testId="visits"
      button "Box" commandfor="box" command="show-modal"
      dialog id="box" aria-label="Box":
        textarea aria-label="Boxed" ${draft}
        input aria-label="Title"
        button "Close" commandfor="box" command="close"
      for i in range(48) key=i:
        text i.toString()
`);
    const built=Bun.spawnSync([cli,'--static-web','build',app,'--out',out,'--json']);
    expect(built.exitCode,built.stdout.toString().slice(0,1200)).toBe(0);
    server=site(out);
    browser=await suiteBrowser(engine);
    const page=await browser.newPage({viewport:{width:800,height:640}});
    page.setDefaultTimeout(4000);
    await page.goto(server.url);
    const field=page.getByLabel('Draft');
    await field.getByText('Weekly review',{exact:true}).waitFor();
    const padding=()=>page.getByRole('textbox').evaluateAll(nodes=>nodes.map(n=>getComputedStyle(n).paddingInlineStart));
    expect(await padding()).toEqual(['36px','28px','28px','0px','0px','28px','28px','28px']);
    const limited=page.getByLabel('Limited'),focused=()=>page.evaluate(()=>document.activeElement.ariaLabel);
    await limited.focus();
    await limited.evaluate(n=>n.setSelectionRange(3,3));
    // The handle stands between its field and the next one.
    for(const [key,name] of [['Tab','Move block'],['Tab','Pointer'],['Shift+Tab','Limited'],['Tab','Move block'],
      ['Shift+Tab','Limited'],['Tab','Move block']]){
      await page.keyboard.press(key);
      expect(await focused()).toBe(name);
    }
    // Tab passes the field on its way out of the handle, without a focus event.
    expect(await page.getByTestId('visits').textContent()).toBe('3');
    const live=page.getByLabel('Live');
    await live.focus();
    await page.keyboard.press('Tab');
    expect(await live.evaluate(n=>n===document.activeElement)).toBe(true);
    await limited.focus();
    await page.keyboard.press('Tab');
    await page.keyboard.press('ArrowDown');
    // Swapping the heading and paragraph needs one more newline.
    expect(await page.getByRole('menuitem',{name:'Move block down'}).isDisabled()).toBe(true);
    await page.keyboard.press('Escape');
    await page.getByRole('button',{name:'Box'}).click();
    await page.getByLabel('Boxed').click();
    for(const name of ['Move block','Title']){
      await page.keyboard.press('Tab');
      expect(await focused()).toBe(name);
    }
    await page.getByRole('button',{name:'Close'}).click();
    await page.setViewportSize({width:540,height:640});
    expect(await limited.evaluate(n=>getComputedStyle(n).paddingLeft)).toBe('42px');
    await page.evaluate(()=>document.documentElement.dir='rtl');
    expect(await padding()).toEqual(['36px','40px','28px','0px','0px','28px','28px','28px']);
    await page.getByRole('button',{name:'Widen'}).click();
    expect(await live.evaluate(n=>getComputedStyle(n).paddingRight)).toBe('38px');
    await field.focus();
    await field.evaluate(n=>n.setSelectionRange(3,3));
    await page.keyboard.press('Tab');
    await page.keyboard.press('Enter');
    await page.keyboard.press('Enter');
    expect(await field.evaluate(n=>n.value)).toBe('Onboarding plan\n\n# Weekly review');
  }finally{
    server?.close();
    await browser?.close();
    rmSync(app,{recursive:true,force:true});
  }
},30000);

test.each(engines)('%s: changing Markdown and its field keep the lists, quotes and code of fixed Markdown',async engine=>{
  const app=mkdtempSync(join(tmpdir(),'exact-structure-')),out=join(app,'site');
  const long='Ask both teams which list they keep';
  const source=`# Plan\n\n- ${long}\n  - Sales\n    - North\n- [x] Done\n\n3. three\n\n> Quoted\n> > Inner\n> - ${long}\n>     - Small\n\n\`\`\`\nlet a;\n\`\`\`\n\n---`;
  let browser,server;
  try{
    writeFileSync(join(app,'app.json'),JSON.stringify({name:'Notes',app:{name:'Notes',id:'dev.exact.notes'},
      web_live_markdown:true,web_styled_markdown:true}));
    writeFileSync(join(app,'app.contract'),`component App:
  state open = false
  state body = ${JSON.stringify(source)}
  action show:
    open = true
  view:
    column width=220:
      button "Edit" press=show
      if open:
        textarea aria-label="Draft" markup="markdown" bind=body
      text body testId="live" markup="markdown"
      text ${JSON.stringify(source)} testId="fixed" markup="markdown"
`);
    const built=Bun.spawnSync([cli,'--static-web','build',app,'--out',out,'--json']);
    expect(built.exitCode,built.stdout.toString().slice(0,1200)).toBe(0);
    server=site(out);
    browser=await suiteBrowser(engine);
    const page=await browser.newPage(),errors=[];
    page.on('pageerror',e=>errors.push(e.message));
    page.setDefaultTimeout(4000);
    await page.goto(server.url);
    // Elements, their numbers and the left edges of each item's text, without the runs inside.
    const outline=id=>page.getByTestId(id).evaluate(root=>{
      const left=root.getBoundingClientRect().left;
      return [...root.querySelectorAll('h1,ul,ol,li,blockquote')].map(n=>{
        const path=[];
        for(let p=n;p!==root;p=p.parentElement)path.unshift(p.tagName);
        const texts=document.createTreeWalker(n,NodeFilter.SHOW_TEXT);
        let edges=[];
        while(n.tagName==='LI'&&texts.nextNode()){
          const range=document.createRange();
          range.selectNodeContents(texts.currentNode);
          if(!texts.currentNode.data.trim()||texts.currentNode.data.startsWith('▎'))continue;
          edges=Array.from(range.getClientRects()).filter(b=>b.width>8).map(b=>Math.round(b.left-left));
          break;
        }
        return [path.join('>'),n.value||'',[...new Set(edges)]];
      });
    });
    const live=page.getByTestId('live');
    await live.locator('li').first().waitFor();
    const fixed=await outline('fixed');
    // A wrapped line, without its hanging space, starts under the text of its item, one step in for each level.
    expect(fixed.filter(([,,edges])=>edges.length).map(([,,edges])=>edges)).toEqual([[40],[80],[120],[40],[40],[40],[120]]);
    expect(await outline('live')).toEqual(fixed);
    expect(await live.getByText('Quoted').evaluate(n=>getComputedStyle(n).opacity)).toBe('0.62');
    // The bar of a quoted item is as small as its bullet, which has a wrapper of its own.
    const bar=id=>page.getByTestId(id).getByText('▎').last().evaluate(n=>getComputedStyle(n).fontSize);
    expect(await bar('fixed')).toBe('12px');
    expect(await bar('live')).toBe('12px');

    await page.getByRole('button',{name:'Edit'}).click();
    const field=page.getByLabel('Draft');
    await field.locator('[data-exact-line=rule]').waitFor();
    const lines=()=>field.evaluate(n=>[...n.children].map(line=>
      ['line','level','quote'].map(name=>line.getAttribute('data-exact-'+name)??'').join(' ').trim()));
    expect(await lines()).toEqual(['h1','','bullet 1','bullet 2','bullet 3','done 1','','ordered 1','',
      'body  1','body  2','bullet 1 1','bullet 3 1','','fence','code','fence','','rule']);
    const text=n=>field.locator('[data-exact-line]',{hasText:n}).last().evaluate(line=>{
      const left=line.parentElement.getBoundingClientRect().left;
      return [...line.children].filter(n=>!n.hasAttribute('data-exact-marker')).flatMap(n=>
        Array.from(n.getClientRects()).filter(b=>b.width>8).map(b=>Math.round(b.left-left)));
    });
    expect([await text('Sales'),await text('North'),await text('three'),new Set(await text(long))])
      .toEqual([[80],[120],[40],new Set([54])]);
    const style=(kind,name)=>field.locator(`[data-exact-line=${kind}]`).first().evaluate((n,name)=>getComputedStyle(n)[name],name);
    expect(await style('code','backgroundColor')).not.toBe('rgba(0, 0, 0, 0)');
    expect(await style('rule','backgroundImage')).toContain('gradient');
    // A quotation dims its whole line, with the bullet of an item.
    expect(await field.locator('[data-exact-marker]').evaluateAll(n=>n.map(n=>
      getComputedStyle(n).opacity*getComputedStyle(n.parentElement).opacity))).toEqual(Array(7).fill(.62));
    // Without a layer around the defaults, their higher specificity would win.
    await page.addStyleTag({content:':where([data-exact-line=code]){background-color:rgb(1,2,3)}'});
    expect(await style('code','backgroundColor')).toBe('rgb(1, 2, 3)');
    expect(await field.getByText('Done').evaluate(n=>getComputedStyle(n).textDecorationLine)).toBe('line-through');

    // The lines are elements. Keys cross them as they cross the lines of plain text.
    const put=(value,start,end=start)=>field.evaluate((n,[value,start,end])=>{
      n.focus();n.value=value;n.setSelectionRange(start,end);
      n.dispatchEvent(new InputEvent('input',{bubbles:true}));
    },[value,start,end]);
    const state=()=>field.evaluate(n=>[n.value,n.selectionStart,n.selectionEnd]);
    // The level replaces the source spaces before a number, as it does before a bullet or a box.
    await put('- a\n  1. b\n     - [ ] c\n\n>   2. d',0);
    expect(await field.locator('[data-exact-level]').evaluateAll(n=>n.map(n=>n.textContent)))
      .toEqual(['• a\n','1. b\n','☐ c\n','2. d']);
    // Every row of an item starts at the edge of its level, also beside a wide marker.
    const rows=font=>field.evaluate((n,font)=>{
      n.style.font=font;
      return [...n.querySelectorAll('[data-exact-level]')].map(line=>{
        const style=getComputedStyle(line),rtl=style.direction==='rtl',edge=line.getBoundingClientRect();
        const text=document.createRange(),starts=new Map();
        text.selectNodeContents(line.querySelector('[data-exact-marker]+span'));
        for(const {top,left,right,width} of text.getClientRects())if(width>4){
          const row=Math.round(top),start=rtl?edge.right-right:left-edge.left;
          starts.set(row,Math.min(starts.get(row)??Infinity,Math.round(start-parseFloat(style.paddingInlineStart))));
        }
        return [...starts.values()];
      });
    },font);
    for(const [dir,words] of [['ltr',long],['rtl','לשאול את שני הצוותים איזו רשימה הם שומרים']]){
      await put(['- ','- [ ] ','- [x] ','1. ','10. ','- a\n  - ','- a\n  - [ ] ','> 10. '].map(mark=>mark+words).join('\n\n'),0);
      await field.evaluate((n,dir)=>n.style.direction=dir,dir);
      for(const font of ['16px system-ui','16px monospace','28px monospace']){
        const starts=await rows(font);
        expect(starts.filter(n=>n.length>1).length).toBeGreaterThanOrEqual(8);
        expect(starts.map(n=>[...new Set(n)])).toEqual(Array(10).fill([0]));
      }
      // Seeded: the next tab stop is one hang too far beside a wide marker.
      const seed=await page.addStyleTag({content:'[data-exact-line]>[data-exact-marker]{word-spacing:0;display:inline}'+
        '[data-exact-line]>[data-exact-marker]::after{content:"\\9"}'});
      const off=async font=>(await rows(font)).filter(([first,next])=>next!==undefined&&first!==next).length;
      expect(await off('16px monospace')).toBeGreaterThan(4);
      // Firefox places a tab of a right-to-left line wrongly in every font.
      expect(await off('16px system-ui')>4).toBe(engine==='firefox'&&dir==='rtl');
      await seed.evaluate(n=>n.remove());
      await put('- a\n- '+words.slice(0,4),6+4);
      for(const key of ['Home','End'])await page.keyboard.press(key);
      expect((await state()).slice(1)).toEqual([10,10]);
    }
    await field.evaluate(n=>{n.style.font='';n.style.direction='';});
    // A quoted divider keeps the bar, which touches the edge that the text starts from.
    await put('> a\n>\n> ---',0);
    const bars=()=>field.locator('[data-exact-quote]').evaluateAll(n=>n.map(n=>{
      const s=getComputedStyle(n);
      return [s.backgroundImage.match(/-?\d+deg/)?.[0],s.backgroundPositionX.split(',')[0]];
    }));
    expect(await bars()).toEqual(Array(3).fill(['90deg','0px']));
    await field.evaluate(n=>n.dir='rtl');
    expect(await bars()).toEqual(Array(3).fill(['-90deg','100%']));
    await field.evaluate(n=>n.removeAttribute('dir'));
    const cases=[
      ['a\n\nb',3,3,['ArrowUp'],['a\n\nb',2,2]],
      ['a\n\nb',2,2,['ArrowUp'],['a\n\nb',0,0]],
      ['a\n\nb',3,3,['Backspace'],['a\nb',2,2]],
      ['a\n\nb',1,1,['Delete'],['a\nb',1,1]],
      ['a b\n\nc',2,2,['Backspace'],['ab\n\nc',1,1]],
      ['- one\n- two',11,11,['Home','End'],['- one\n- two',11,11]],
      ['- one\n- two',5,5,['Enter','x'],['- one\n- x\n- two',9,9]],
      ['- one\n  - two',8,8,['Backspace'],['- one\n - two',7,7]],
      ['- one\n  1. two',8,8,['Backspace'],['- one\n 1. two',7,7]],
      ['one\n\ntwo\n\nthree',2,7,['ControlOrMeta+x'],['ono\n\nthree',2,2]],
      ['> one\n\ntwo',0,10,['Backspace','x'],['x',1,1]],
    ];
    for(const [value,start,end,keys,after] of cases){
      await put(value,start,end);
      for(const key of keys)await page.keyboard.press(key);
      expect(await state(),JSON.stringify([value,start,keys])).toEqual(after);
    }
    // Commands without a key on every platform, such as Command-Backspace. A plain field gives the same text.
    const cdp=engine==='chromium'&&await page.context().newCDPSession(page);
    for(const [command,value,start,after] of [
      ['deleteToBeginningOfLine','one\ntwo',4,['onetwo',3,3]],
      ['deleteToBeginningOfLine','- one\n  - two',8,['- one\n- two',6,6]],
      ['deleteToBeginningOfLine','- one\n  - two',12,['- one\no',6,6]],
      ['deleteWordBackward','- one\n  - two',8,['- one\n- two',6,6]],
    ]){
      await put(value,start);
      if(cdp)await cdp.send('Input.dispatchKeyEvent',{type:'rawKeyDown',commands:[command]});
      else await page.keyboard.press(command==='deleteWordBackward'?'Alt+Backspace':'Meta+Backspace');
      expect(await state(),command+start).toEqual(after);
    }

    // The preview keeps the element of an item that stays, and drops a number that goes.
    await put('3. three\n4. four',0);
    await live.locator('ol').waitFor();
    await live.locator('li').first().evaluate(n=>n.id='kept');
    await put('3. three\n4. four\n5. five',0);
    await live.getByText('five').waitFor();
    expect(await live.locator('li').evaluateAll(n=>n.map(n=>[n.id,n.value]))).toEqual([['kept',3],['',4],['',5]]);
    await put('1. three\n2. four',0);
    await live.getByText('five').waitFor({state:'detached'});
    expect(await live.locator('li').evaluateAll(n=>n.map(n=>n.getAttribute('value')))).toEqual([null,null]);
    expect(errors).toEqual([]);
  }finally{
    server?.close();
    await browser?.close();
    rmSync(app,{recursive:true,force:true});
  }
},30000);

test.each(engines)('%s: Markdown is formatted up to its limit in bytes, and the rest stays source',async engine=>{
  const app=mkdtempSync(join(tmpdir(),'exact-long-markdown-')),out=join(app,'site');
  const limit=65536;
  // Fills the limit, with `end` as its last bytes.
  const fill=end=>'p'.repeat(limit-end.length-1)+'\n'+end;
  const windows=fill('a\r\n\r\n\r\n')+'z',blank='\r\n'+'b'.repeat(limit);
  let browser,server;
  try{
    writeFileSync(join(app,'app.json'),JSON.stringify({name:'Notes',app:{name:'Notes',id:'dev.exact.notes'},
      data:['markdown-tables','markdown-preview'],web_live_markdown:true,web_styled_markdown:true}));
    writeFileSync(join(app,'app.contract'),`component App:
  state open = false
  state body = ""
  state selected = ""
  action show:
    open = true
  action windows:
    body = ${JSON.stringify(windows).replaceAll('\\r','\\u000d')}
  action blank:
    body = ${JSON.stringify(blank).replaceAll('\\r','\\u000d')}
  action pick(s: Selection):
    selected = s.start.toString() + "/" + s.end.toString() + " " + s.text
  view:
    column:
      button "Edit" press=show
      if open:
        textarea aria-label="Draft" markup="markdown" bind=body
      text body testId="live" markup="markdown" user-select="text" selectionchange=pick
      text body testId="table" markup="markdown" data-markdown-tables="true"
      text body testId="preview" markup="markdown" data-markdown-preview="true"
      button "Windows" press=windows
      button "Blank" press=blank
      text selected testId="selected"
`);
    const built=Bun.spawnSync([cli,'--static-web','build',app,'--out',out,'--json']);
    expect(built.exitCode,built.stdout.toString().slice(0,1200)).toBe(0);
    server=site(out);
    browser=await suiteBrowser(engine);
    const page=await browser.newPage(),errors=[];
    page.on('pageerror',e=>errors.push(e.message));
    page.setDefaultTimeout(10000);
    await page.goto(server.url);
    await page.getByRole('button',{name:'Edit'}).click();
    const field=page.getByLabel('Draft'),live=page.getByTestId('live'),table=page.getByTestId('table');
    // The app draws the new source in the same turn as the input.
    const put=value=>field.evaluate((n,value)=>{
      n.focus();n.value=value;n.setSelectionRange(value.length,value.length);
      n.dispatchEvent(new InputEvent('input',{bubbles:true}));
    },value);
    const items=()=>field.locator('[data-exact-line=bullet]').count();
    const text=node=>node.evaluate(n=>n.textContent);
    await put('**ready**');
    await live.getByText('ready',{exact:true}).waitFor();

    // 1,000 items of four pieces each are within the limit.
    await put(Array(1000).fill('- **b** it').join('\n'));
    expect([await items(),await live.locator('li').count()]).toEqual([1000,1000]);
    expect([await text(field),await text(live)].some(s=>s.includes('**'))).toBe(false);

    // The limit counts the 123 bytes of a line, not its 43 units.
    const words='日本'.repeat(20),line='- '+words+'\n',full=line.repeat(600)+'\n**end**';
    await put(full);
    const cut=Math.floor(limit/123);
    expect([await items(),await live.locator('li').count()]).toEqual([cut,cut]);
    const rest=full.slice(cut*line.length);
    expect(await live.evaluate(n=>[n.lastElementChild.tagName,n.lastElementChild.textContent])).toEqual(['DIV',rest]);
    // A selection across the end of the formatted part keeps its source offsets.
    await live.evaluate(n=>{
      const item=[...n.querySelectorAll('li')].at(-1),range=document.createRange();
      const texts=document.createTreeWalker(item,NodeFilter.SHOW_TEXT);
      range.setStart(texts.nextNode(),0);range.setEnd(n.lastElementChild.firstChild,3);
      getSelection().removeAllRanges();getSelection().addRange(range);
    });
    const at=cut*line.length;
    await page.waitForFunction(()=>document.querySelector('[data-testid=selected]').textContent);
    expect(await text(page.getByTestId('selected'))).toBe(`${at-line.length+2}/${at+3} ${words}\n- 日`);

    // The last lines of the field stay editable source.
    const long='- **b** it\n'.repeat(6000)+'**end**';
    await put(long);
    const drawn=Math.floor(limit/11);
    expect(await items()).toBe(drawn);
    expect(await field.evaluate(n=>[...n.children].at(-1).textContent)).toBe('**end**');
    await page.keyboard.type('!');
    expect(await field.evaluate(n=>[n.value,n.selectionStart])).toEqual([long+'!',long.length+1]);
    // One line over the limit has no whole line to format.
    await put('**a** '+'b'.repeat(limit));
    expect(await live.evaluate(n=>[n.childElementCount,n.textContent.slice(0,6)])).toEqual([0,'**a** ']);

    // A table has no limit of its own. Filling short rows has one.
    const cells=()=>table.evaluate(n=>[n.querySelectorAll('tr').length,n.querySelectorAll('td').length]);
    await put('| a | b |\n|---|---|\n'+'| **c** | d |\n'.repeat(400));
    expect(await cells()).toEqual([401,800]);
    await put('|'+'a|'.repeat(300)+'\n|'+'-|'.repeat(300)+'\n'+'|x|\n'.repeat(300));
    expect(await cells()).toEqual([301,300]);
    // Two tables of 201 filled rows with 200 cells pass the limit of 65,536 together.
    const wide='|'+'a|'.repeat(200)+'\n|'+'-|'.repeat(200)+'\n'+'|x|\n'.repeat(200);
    await put(wide+'\n'+wide);
    expect(await cells()).toEqual([402,200*200+200]);

    // The break before the rest is outside a table and the marker of an item.
    const tail=node=>node.evaluate(n=>[n.querySelector('table')?.textContent,n.lastElementChild.textContent]);
    await put(fill('| a | b |\n|---|---|\n')+'| 1 | 2 |');
    expect(await tail(table)).toEqual(['ab','| 1 | 2 |']);
    await put(fill('- a\n- \n')+'- b');
    expect(await live.locator('li').last().evaluate(n=>[n.firstElementChild.textContent,n.textContent])).toEqual(['','\n']);
    // Blank lines at the limit belong to the rest, also with CRLF.
    await page.getByRole('button',{name:'Windows'}).click();
    expect((await tail(live))[1]).toBe('\r\n\r\nz');
    // A blank line is no part to format.
    await page.getByRole('button',{name:'Blank'}).click();
    expect(await live.evaluate(n=>[n.childElementCount,n.textContent.slice(0,3)])).toEqual([0,'\r\nb']);
    // A part that shows nothing, here an opening fence, leaves the rest whole.
    await put('```\n'+'b'.repeat(limit));
    expect(await text(live)).toBe('\n'+'b'.repeat(limit));
    // A preview without words before the limit shows the source and has no title.
    const preview=page.getByTestId('preview');
    for(const start of ['\n','```\n']){
      await put('Title');
      expect(await preview.getAttribute('title')).toBe('Title');
      await put(start+'b'.repeat(limit));
      expect((await text(preview)).slice(0,start.length+1)).toBe(start+'b');
      expect(await preview.getAttribute('title')).toBe(null);
    }
    expect(errors).toEqual([]);
  }finally{
    server?.close();
    await browser?.close();
    rmSync(app,{recursive:true,force:true});
  }
},30000);

test.each(engines)('%s: a page without a field draws links and tables, and a development page names a link that is off',async engine=>{
  const app=mkdtempSync(join(tmpdir(),'exact-read-links-')),out=join(app,'site');
  const body='## Trail\n\n[Map](https://example.org/map)\n\n| a |\n|---|\n| b |';
  let browser;
  try{
    writeFileSync(join(app,'app.json'),JSON.stringify({name:'Reader',app:{name:'Reader',id:'dev.exact.reader'},
      data:['markdown-links','markdown-source-selection','markdown-tables'],web_live_markdown:true}));
    browser=await suiteBrowser(engine);
    const on=' data-markdown-links="true" data-markdown-tables="true" data-markdown-source-selection="true"';
    for(const [options,dev] of [['',false],['',true],[on,true]]){
      writeFileSync(join(app,'app.contract'),`component App:
  state body = ""
  state at = ""
  action open:
    body = ${JSON.stringify(body)}
  action pick(s: Selection):
    at = body.slice(s.start)
  view:
    column:
      button "Open" press=open
      text body testId="body" markup="markdown" selectionchange=pick${options}
      text at testId="at"
      text body testId="again" markup="markdown"${options}
`);
      const built=Bun.spawnSync([cli,'--static-web','build',app,...dev?['--dev']:[],'--out',out,'--json']);
      expect(built.exitCode,built.stdout.toString().slice(0,1200)).toBe(0);
      const page=await browser.newPage(),said=[];
      page.setDefaultTimeout(4000);
      page.on('pageerror',e=>said.push(e.message));
      page.on('console',m=>{if(m.type()==='warning')said.push(m.text());});
      await page.goto('file://'+out+'/index.html');
      await page.getByRole('button',{name:'Open'}).click();
      const text=page.getByTestId('body');
      if(options){
        await text.getByRole('heading',{name:'Trail'}).waitFor();
        expect(await text.getByRole('link',{name:'Map'}).getAttribute('href')).toBe('https://example.org/map');
        expect(await text.locator('td').textContent()).toBe('b');
        // A click reports its place in the source.
        await text.getByRole('heading').click({position:{x:1,y:8}});
        await until(async()=>await page.getByTestId('at').textContent()===body.slice(3),'source offset');
      }else await text.getByText('## Trail').waitFor();
      const warned=dev&&!options?[expect.stringContaining('set data-markdown-links="true"')]:[];
      expect(said).toEqual(warned);
      await page.close();
    }
  }finally{
    await browser?.close();
    rmSync(app,{recursive:true,force:true});
  }
},30000);

test.each(engines.flatMap(engine=>[[engine,''],[engine,'labels']]))
('%s: the styled field keeps the lines that an edit leaves alone, and draws what a full build draws %s',async(engine,labels)=>{
  const app=mkdtempSync(join(tmpdir(),'exact-kept-lines-')),out=join(app,'site');
  const atoms=labels?' atoms="mention" atomFaces=faces atompress=pressed':'';
  let browser,server;
  try{
    writeFileSync(join(app,'app.json'),JSON.stringify({name:'Notes',app:{name:'Notes',id:'dev.exact.notes'},
      web_styled_markdown:true}));
    writeFileSync(join(app,'app.contract'),`${labels&&'atom mention prefix="@"\n'}component App:
  state open = false
  state body = ""
  state other = ""${labels&&`
  state faces: AtomFace[] = [AtomFace(source="@ada", label="Ada", icon="", title="", color="", backgroundColor="", direction="", ariaLabel="")]
  action pressed(e: AtomEvent):
    other = e.source`}
  action show:
    open = true
  view:
    column:
      button "Edit" press=show
      if open:
        textarea aria-label="Draft" markup="markdown" bind=body${atoms}
        textarea aria-label="Full" markup="markdown" bind=other${atoms}
`);
    const built=Bun.spawnSync([cli,'--static-web','build',app,'--out',out,'--json']);
    expect(built.exitCode,built.stdout.toString().slice(0,1200)).toBe(0);
    server=site(out);
    browser=await suiteBrowser(engine);
    const page=await browser.newPage(),errors=[];
    page.on('pageerror',e=>errors.push(e.message));
    page.setDefaultTimeout(4000);
    await page.goto(server.url);
    await page.getByRole('button',{name:'Edit'}).click();
    const field=page.getByLabel('Draft');
    const put=value=>field.evaluate((n,value)=>{
      n.focus();n.value=value;n.setSelectionRange(value.length,value.length);
      n.dispatchEvent(new InputEvent('input',{bubbles:true}));
    },value);
    await put('- ready');
    await field.locator('[data-exact-line=bullet]').waitFor();

    // The count of lines that the next edits replace.
    const mark=()=>field.evaluate(n=>{for(const line of n.children)line._kept=true});
    const fresh=()=>field.evaluate(n=>Array.from(n.children).filter(line=>!line._kept).length);
    await put(Array(400).fill('- **b** it @ada').join('\n'));
    await mark();
    await page.keyboard.type('!');
    expect(await fresh()).toBe(1);
    await field.evaluate(n=>n.setSelectionRange(160,160));
    await mark();
    await page.keyboard.press('Enter');
    await page.keyboard.type('new');
    expect(await fresh()).toBe(2);
    // Drawing the same text again leaves the caret to the browser.
    expect(await field.evaluate(n=>{
      const own=Selection.prototype.setBaseAndExtent;
      let calls=0;
      Selection.prototype.setBaseAndExtent=function(...points){calls++;return own.apply(this,points)};
      n._styled.refresh();
      Selection.prototype.setBaseAndExtent=own;
      return calls;
    })).toBe(0);
    // An opened fence makes one block of code of all lines after it, until it goes.
    await put('a\n\n- b\n- c\n\nd');
    await field.evaluate(n=>n.setSelectionRange(1,1));
    await page.keyboard.press('Enter');
    await page.keyboard.type('```');
    const kinds=()=>field.locator('[data-exact-line]').evaluateAll(n=>n.map(n=>n.getAttribute('data-exact-line')).join(' '));
    expect(await kinds()).toBe('body fence code');
    await page.keyboard.press('ControlOrMeta+z');
    expect(await kinds()).toBe('body bullet bullet body');

    const same=()=>field.evaluate(n=>{
      const full=document.querySelector('[aria-label=Full]');
      full.value='';full.value=n.value;
      const at=(root,node,k)=>{
        const path=[k];
        for(;node!==root;node=node.parentNode)path.unshift([...node.parentNode.childNodes].indexOf(node));
        return path.join('.');
      };
      const points=(root,r)=>[at(root,r.startContainer,r.startOffset),at(root,r.endContainer,r.endOffset)].join();
      const tokens=root=>JSON.stringify([...root.querySelectorAll('[data-exact-atom]')].map(n=>n._token));
      const sites=root=>Array.from({length:n.value.length+1},(_,i)=>points(root,root.createValueRange(i,i))).join(' ');
      const facts=root=>[root.innerHTML,tokens(root),sites(root)];
      const mine=facts(n),built=facts(full);
      const caret=points(n,getSelection().getRangeAt(0));
      return mine.every((fact,i)=>fact===built[i])&&caret===points(full,full.createValueRange(n.selectionStart,n.selectionEnd))
        ?'same':{value:n.value,selection:[n.selectionStart,n.selectionEnd],mine,built,caret};
    });
    // The same words in another style.
    await put('*b*\n\n- c\n- d');
    await put('**b**\n\n- c\n- d');
    expect(await same()).toBe('same');
    // A browser can also remove a line, or add an element beside the lines.
    for(const edit of [n=>n.children[1].remove(),n=>n.children[1].before(document.createElement('p'))]){
      await field.evaluate(edit);
      await field.evaluate(n=>n._styled.refresh());
      expect(await same()).toBe('same');
    }

    const seed=11719;
    let state=seed;
    const below=n=>(state=(Math.imul(state,1103515245)+12345)>>>0,(state>>>8)%n),pick=list=>list[below(list.length)];
    const keys=['x','y',' ',' ','*','**','`','```','|','[','](https://example.org)','#','- ','> ','1. ','  ','~~','@ada','@bo','---'];
    const pastes=['- a\n- b @bo','```\nlet a;\n```\n','3. x\n4. y\n','| a | b |\n|---|---|\n| 1 | 2 |\n','**bold\nbreak**',
      '[two\nlines](https://example.org)','\n\n','> q\n> - z\n','- [x] done\n  - [ ] not','# T\n'];
    const cdp=engine==='chromium'&&await page.context().newCDPSession(page);
    await put(pastes.join('\n'));
    for(let step=0;step<240;step++){
      if(below(2))await field.evaluate((n,[a,size])=>{
        const at=Math.floor(a*n.value.length);
        n.setSelectionRange(at,at+size);
      },[below(1000)/1000,below(4)?0:below(30)]);
      const kind=pick(['type','type','type','enter','back','back','delete','paste','undo','undo','redo','compose']);
      if(kind==='type')await page.keyboard.type(pick(keys));
      else if(kind==='enter')await page.keyboard.press('Enter');
      else if(kind==='back')await page.keyboard.press('Backspace');
      else if(kind==='delete')await page.keyboard.press('Delete');
      else if(kind==='undo')await page.keyboard.press('ControlOrMeta+z');
      else if(kind==='redo')await page.keyboard.press('ControlOrMeta+Shift+z');
      else if(kind==='paste')await field.evaluate((n,text)=>{
        const clipboardData=new DataTransfer();
        clipboardData.setData('text/plain',text);
        n.dispatchEvent(new ClipboardEvent('paste',{clipboardData,cancelable:true}));
      },pick(pastes));
      else if(cdp){
        await cdp.send('Input.imeSetComposition',{text:'に',selectionStart:1,selectionEnd:1});
        await cdp.send('Input.imeSetComposition',{text:'にほ',selectionStart:2,selectionEnd:2});
        // An empty commit cancels the composition.
        await cdp.send('Input.insertText',{text:pick(['日本',''])});
      }
      expect(await same(),`seed ${seed}, step ${step}: ${kind}`).toBe('same');
    }
    expect(errors).toEqual([]);
  }finally{
    server?.close();
    await browser?.close();
    rmSync(app,{recursive:true,force:true});
  }
},60000);

test.each(engines)('%s: a press on the box of a task ticks it and moves nothing',async engine=>{
  const app=mkdtempSync(join(tmpdir(),'exact-tasks-')),out=join(app,'site');
  const long='Send the notes to both of the teams before noon';
  const source=`# Plan\n- [ ] ${long}\n- [x] Book the rooms\n  - [ ] Ask\n> - [X] Quoted\n- Milk [ ]`;
  let browser,server;
  try{
    writeFileSync(join(app,'app.json'),JSON.stringify({name:'Notes',app:{name:'Notes',id:'dev.exact.notes'},
      web_live_markdown:true,web_styled_markdown:true}));
    writeFileSync(join(app,'app.contract'),`component App:
  state open = false
  state draft = ${JSON.stringify(source)}
  state edits = 0
  state saves = 0
  state locked = false
  state refuses = false
  action show:
    open = true
  action edit(value: string):
    if !refuses:
      draft = value
    edits = edits + 1
  action refuse:
    refuses = !refuses
  action save(value: string):
    saves = saves + 1
  action lock:
    locked = !locked
  view:
    column width=260:
      button "Edit" press=show
      button "Lock" press=lock
      button "Refuse" press=refuse
      input aria-label="Other"
      if open:
        textarea aria-label="Page" value=draft input=edit change=save markup="markdown" readonly=locked
      text draft testId="out"
      text (edits.toString() + "/" + saves.toString()) testId="count"
`);
    const built=Bun.spawnSync([cli,'--static-web','build',app,'--out',out,'--json']);
    expect(built.exitCode,built.stdout.toString().slice(0,1200)).toBe(0);
    server=site(out);
    browser=await suiteBrowser(engine);
    for(const touch of [false,true]){
      const page=await browser.newPage({hasTouch:touch}),errors=[];
      page.on('pageerror',e=>errors.push(e.message));
      page.setDefaultTimeout(4000);
      await page.goto(server.url);
      await page.getByRole('button',{name:'Edit'}).click();
      const field=page.getByLabel('Page'),other=page.getByLabel('Other');
      const line=text=>field.locator('[data-exact-line]',{hasText:text});
      await line('Quoted').waitFor();
      const press=(x,y)=>touch?page.touchscreen.tap(x,y):page.mouse.click(x,y);
      // Presses at an offset from the start and the middle of the sign.
      const box=async(text,dx=4,dy=0)=>{
        const {x,y,height}=await line(text).locator('[data-exact-marker]').boundingBox();
        await press(x+dx,y+height/2+dy);
      };
      const model=()=>page.getByTestId('out').textContent();
      const count=()=>page.getByTestId('count').textContent();
      const live=()=>field.evaluate(n=>[n.value.slice(n.selectionStart,n.selectionEnd),n.selectionDirection,document.activeElement.ariaLabel]);
      const kind=text=>line(text).getAttribute('data-exact-line');
      const sent=source.replace('[ ] Send','[x] Send');

      // The focus stays in another field, so the change is reported at once.
      await other.focus();
      await box('Send');
      expect(await model()).toBe(sent);
      expect(await kind('Send')).toBe('done');
      expect(await count()).toBe('1/1');
      expect(await page.evaluate(()=>document.activeElement.ariaLabel)).toBe('Other');
      await box('Send');
      expect(await model()).toBe(source);
      expect(await count()).toBe('2/2');
      // An edit that the action refuses is no change.
      const refuse=page.getByRole('button',{name:'Refuse'});
      await refuse.click();
      await box('Send');
      expect(await model()).toBe(source);
      expect(await count()).toBe('3/2');
      await refuse.click();
      // A change is reported once, also when the action moves the focus into the field or out of it.
      for(const [from,to,counted] of [['Other','Page','4/3'],['Page','Other','5/4']]){
        await page.getByLabel(from).focus();
        await field.evaluate((n,to)=>n.addEventListener('input',()=>document.querySelector(`[aria-label=${to}]`).focus(),{once:true}),to);
        await box('Send');
        await other.focus();
        expect(await count()).toBe(counted);
      }
      expect(await model()).toBe(source);

      // The gutter beside the box belongs to it, and a backward selection stays.
      await field.focus();
      const at=source.indexOf('rooms');
      await field.evaluate((n,at)=>n.setSelectionRange(at,at+5,'backward'),at);
      const nodes=await field.evaluateHandle(()=>[getSelection().anchorNode,getSelection().focusNode]);
      let text=source;
      for(const [name,from,to,dx,dy] of [
        ['Send','[ ] Send','[x] Send',-12,0],['Book','[x] Book','[ ] Book',20,0],['Ask','[ ] Ask','[x] Ask',-50,0],
        ['Quoted','[X] Quoted','[ ] Quoted',4,0],['Quoted','[ ] Quoted','[x] Quoted',4,8],
      ]){
        await box(name,dx,dy);
        expect(await model(),name).toBe(text=text.replace(from,to));
        expect(await live(),name).toEqual(['rooms','backward','Page']);
      }
      expect(await nodes.evaluate(([a,b])=>getSelection().anchorNode===a&&getSelection().focusNode===b)).toBe(true);
      expect(await count()).toBe('10/4');
      if(touch){
        // Without the cancel iOS moves the caret of a focused field. Elsewhere a touch may scroll the page.
        const canceled=page.evaluate(()=>new Promise(done=>{
          const all=[];
          addEventListener('touchstart',e=>{if(all.push(e.defaultPrevented)===3)done(all)});
        }));
        await box('Quoted');
        await box('Milk');
        await other.focus();
        await box('Quoted');
        expect(await canceled).toEqual([true,false,false]);
        expect(await count()).toBe('12/6');
        await field.focus();
        await field.evaluate((n,at)=>n.setSelectionRange(at,at+5,'backward'),at);
        for(let i=0;i<2;i++)await page.keyboard.press('ControlOrMeta+z');
        expect(await model()).toBe(text);
        await field.evaluate((n,at)=>n.setSelectionRange(at,at+5,'backward'),at);
      }
      // Each press is one step.
      for(const back of [text.replace('[x] Quoted','[ ] Quoted'),text.replace('[x] Quoted','[X] Quoted')]){
        await page.keyboard.press('ControlOrMeta+z');
        expect(await model()).toBe(back);
      }
      await page.keyboard.press('ControlOrMeta+Shift+z');
      expect(await kind('Quoted')).toBe('task');
      await page.keyboard.press('ControlOrMeta+z');
      text=text.replace('[x] Quoted','[X] Quoted');
      expect(await live()).toEqual(['rooms','backward','Page']);

      // Words, a bullet and brackets that are no box take the caret.
      const edits=await count();
      const words=(name,i)=>line(name).evaluate((n,i)=>{
        const range=document.createRange();
        range.setStart(n.querySelector('[data-exact-marker]+span').firstChild,i);
        const [box]=range.getClientRects();
        return [box.left+1,box.top+box.height/2];
      },i);
      const caret=()=>field.evaluate(n=>n.selectionStart);
      // The other engines' drivers send taps without the selection they make.
      if(!touch||engine==='chromium'){
        await press(...await words('Book',5));
        expect(await caret()).toBe(text.indexOf('Book')+5);
        await box('Milk');
        expect(await caret()).toBeGreaterThanOrEqual(text.lastIndexOf('\n'));
        // The second row of a wrapped task has no box beside it.
        const {x,y,height}=await line('Send').boundingBox();
        await press(x+20,y+height-4);
        expect(await caret()).toBeGreaterThan(text.indexOf('Send'));
        // Nor have its words, where the box hangs beside them and the rows are lower than the target.
        await field.evaluate(n=>n.style.lineHeight='16px');
        await line('Send').evaluate(n=>n.style.setProperty('--exact-hang','0em'));
        const below=await line('Send').evaluate(n=>{
          const {left,top}=n.getBoundingClientRect(),{paddingLeft}=getComputedStyle(n);
          return [left+parseFloat(paddingLeft)+2,top+20];
        });
        await press(...below);
        expect(await model()).toBe(text);
        await field.evaluate(n=>n.style.lineHeight='');
        await line('Send').evaluate(n=>n.style.removeProperty('--exact-hang'));
        // Space above the first row adds nothing below it.
        const gutter=await line('Send').evaluate(n=>{
          n.style.paddingTop='30px';
          const {left,bottom}=n.querySelector('[data-exact-marker]').getBoundingClientRect();
          return [left+4,bottom+8];
        });
        await press(...gutter);
        expect(await model()).toBe(text);
        await line('Send').evaluate(n=>n.style.paddingTop='');
      }
      if(!touch){
        // A drag that starts on the words and ends on the box selects.
        const mark=await line('Book').locator('[data-exact-marker]').boundingBox();
        await page.mouse.move(...await words('Book',5));
        await page.mouse.down();
        await page.mouse.move(mark.x+4,mark.y+mark.height/2,{steps:4});
        await page.mouse.up();
        expect((await live())[0]).toContain('Book');
        await page.mouse.click(mark.x+4,mark.y+mark.height/2,{button:'right'});
        // A press that ends outside the field is over. A later click without a pointer is not its end.
        await page.mouse.move(mark.x+4,mark.y+mark.height/2);
        await page.mouse.down();
        await other.hover();
        await page.mouse.up();
        await line('Book').locator('[data-exact-marker]').evaluate(n=>n.click());
      }
      // Nor is a click of a script that follows no press.
      await line('Send').locator('[data-exact-marker]').evaluate(n=>{
        const {left,top}=n.getBoundingClientRect();
        n.dispatchEvent(new MouseEvent('click',{bubbles:true,detail:1,clientX:left+4,clientY:top+8}));
      });
      expect(await model()).toBe(text);
      expect(await count()).toBe(edits);

      // Right to left, the box is at the other edge.
      await field.evaluate(n=>n.dir='rtl');
      await box('Ask',30);
      expect(await model()).toBe(text=text.replace('[x] Ask','[ ] Ask'));
      await field.evaluate(n=>n.removeAttribute('dir'));
      // The next edit draws what a field built from nothing does.
      expect(await field.evaluate(n=>{
        n._styled.refresh();
        const kept=n.innerHTML,all=n.value;
        n.value='';n.value=all;
        return kept===n.innerHTML;
      })).toBe(true);
      await field.focus();

      // A field that refuses edits refuses a press. An edit that keeps the length needs no room.
      const cursor=()=>line('Send').locator('[data-exact-marker]').evaluate(n=>getComputedStyle(n).cursor);
      expect(await cursor()).toBe('pointer');
      await field.evaluate((n,max)=>n.setAttribute('maxlength',max),text.length);
      await box('Ask');
      await box('Ask');
      expect(await count()).not.toBe(edits);
      await field.evaluate((n,max)=>n.setAttribute('maxlength',max),text.length-1);
      await box('Send');
      expect(await model()).toBe(text);
      await field.evaluate(n=>n.removeAttribute('maxlength'));
      await page.getByRole('button',{name:'Lock'}).click();
      await page.waitForFunction(()=>document.querySelector('[aria-label=Page]').readOnly);
      expect(await cursor()).not.toBe('pointer');
      await box('Send');
      await page.getByRole('button',{name:'Lock'}).click();
      await page.waitForFunction(()=>!document.querySelector('[aria-label=Page]').readOnly);
      await field.evaluate(n=>n.setAttribute('disabled',''));
      await box('Send');
      await field.evaluate(n=>n.removeAttribute('disabled'));
      expect(await model()).toBe(text);

      if(engine==='chromium'){
        // A tap leaves the keyboard's composition as it is. A mouse press ends it in some browsers.
        const cdp=await page.context().newCDPSession(page);
        // A swipe up from the box is no press.
        const mark=await line('Book').locator('[data-exact-marker]').boundingBox();
        await field.focus();
        for(const [type,x,y] of [['touchStart',mark.x+4,mark.y+8],['touchMove',mark.x+4,mark.y-30],['touchEnd']])
          await cdp.send('Input.dispatchTouchEvent',{type,touchPoints:x?[{x,y}]:[]});
        expect(await model()).toBe(text);
        const word=text.indexOf('Book');
        for(const [name,from,to] of [['Send','[x] Send','[ ] Send'],['Book','[ ] に','[x] に'],['Ask','[ ] Ask','[x] Ask']]){
          await field.focus();
          await field.evaluate((n,at)=>n.setSelectionRange(at,at),word);
          await cdp.send('Input.imeSetComposition',{text:'に',selectionStart:1,selectionEnd:1});
          const before=text.slice(0,word)+'に'+text.slice(word);
          expect(await field.evaluate(n=>n.value)).toBe(before);
          await box(name==='Book'?'に':name);
          const ticked=before.replace(from,to);
          expect(await field.evaluate(n=>n.value),name).toBe(ticked);
          expect(await model(),name).toBe(ticked);
          await cdp.send('Input.insertText',{text:'日本'});
          text=ticked.replace('に','日本');
          expect(await field.evaluate(n=>n.value),name).toBe(text);
          expect(await model(),name).toBe(text);
          expect(await kind(name==='Book'?'日本':name)).toBe(to[1]==='x'?'done':'task');
          // First the word goes, then the tick.
          await page.keyboard.press('ControlOrMeta+z');
          expect(await model(),name).toBe(ticked.replace('に',''));
          await page.keyboard.press('ControlOrMeta+z');
          expect(await model(),name).toBe(before.replace('に',''));
          text=before.replace('に','');
        }
        // A word composed before the sign shares its node and stays too.
        const start=text.lastIndexOf('- ',word);
        await field.evaluate((n,at)=>n.setSelectionRange(at,at),start);
        await cdp.send('Input.imeSetComposition',{text:'に',selectionStart:1,selectionEnd:1});
        await box('Book',20);
        expect(await line('Book').textContent()).toContain('に☑');
        await cdp.send('Input.insertText',{text:'日本'});
        const rest=text.slice(start).replace('[ ]','[x]');
        expect(await model()).toBe(text.slice(0,start)+'日本'+rest);
        await page.keyboard.press('ControlOrMeta+z');
        await page.keyboard.press('ControlOrMeta+z');
        expect(await model()).toBe(text);
        // A composition over the sign leaves nothing to press.
        await field.evaluate((n,at)=>n.setSelectionRange(at,at+5),start);
        await cdp.send('Input.imeSetComposition',{text:'に',selectionStart:1,selectionEnd:1});
        await box('に');
        await cdp.send('Input.insertText',{text:'日本'});
        expect(await model()).toBe(text.slice(0,start)+'日本'+text.slice(start+5));
        await page.keyboard.press('ControlOrMeta+z');
        await cdp.detach();
      }
      expect(errors).toEqual([]);
    }
  }finally{
    server?.close();
    await browser?.close();
    rmSync(app,{recursive:true,force:true});
  }
},60000);

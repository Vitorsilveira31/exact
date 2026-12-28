// Drags, deletions, blank quoted lines, table selections, saved ranges and block handles in fields of the web.
import {afterAll, expect, test} from 'bun:test';
import {mkdtempSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {until,webPublisher} from './support/browser.mjs';
import {site} from './adoption/sites.mjs';

const cli=webPublisher(process.env.EXACT_WEB_PUBLISHER);
const engines=['chromium',...(process.platform==='darwin'?['webkit','firefox']:[])];
const open={};
afterAll(()=>Promise.all(Object.values(open).map(async browser=>(await browser).close())));

/** Publishes `source` and runs `drive` on its page, which must raise no error. */
async function withPage(engine,source,drive){
  const app=mkdtempSync(join(tmpdir(),'exact-edits-')),out=join(app,'site');
  let server,context;
  try{
    writeFileSync(join(app,'app.json'),JSON.stringify({name:'Notes',app:{name:'Notes',id:'dev.exact.notes'},
      data:['markdown-tables','ui-focus-cycle'],web_live_markdown:true,web_styled_markdown:true}));
    writeFileSync(join(app,'app.contract'),source);
    const built=Bun.spawnSync([cli,'--static-web','build',app,'--out',out,'--json']);
    expect(built.exitCode,built.stdout.toString().slice(0,1200)).toBe(0);
    server=site(out);
    context=await (await (open[engine]??=suiteBrowser(engine))).newContext();
    const page=await context.newPage(),errors=[];
    page.on('pageerror',e=>errors.push(e.message));
    page.setDefaultTimeout(5000);
    await page.goto(server.url);
    await drive(page);
    expect(errors).toEqual([]);
  }finally{
    await context?.close();
    server?.close();
    rmSync(app,{recursive:true,force:true});
  }
}
const put=(field,value,start,end=start)=>field.evaluate((n,[value,start,end])=>{
  n.focus();n.value=value;n.setSelectionRange(start,end);
  n.dispatchEvent(new InputEvent('input',{bubbles:true}));
},[value,start,end]);
const state=field=>field.evaluate(n=>[n.value,n.selectionStart,n.selectionEnd]);

const notes=`component App:
  state shown = false
  state body = "a"
  state picked = ""
  state proposals = ""
  state refuses = false
  action show:
    shown = true
  action pick(s: Selection):
    picked = s.text
  action refuse:
    refuses = true
  action propose(e: InputEvent):
    proposals = proposals + " " + e.inputType
    if refuses && e.inputType == "insertFromDrop":
      preventDefault()
  view:
    column width=400:
      button "Edit" press=show
      button "Refuse" press=refuse
      if shown:
        textarea aria-label="Draft" markup="markdown" bind=body beforeinput=propose
        textarea aria-label="Other" value=""
      text body testId="table" markup="markdown" data-markdown-tables="true" user-select="text" selectionchange=pick
      text picked testId="picked"
      text proposals testId="proposals"
`;
async function editor(page){
  await page.getByRole('button',{name:'Edit'}).click();
  const field=page.getByLabel('Draft');
  await put(field,'- ready',0);
  await field.locator('[data-exact-line=bullet]').waitFor();
  return field;
}

test.each(engines)('%s: a drag moves the source of the selection in one edit, and a refused one keeps it',engine=>
  withPage(engine,notes,async page=>{
    const field=await editor(page);
    // The middle of the first box of the character at `i`, or its left edge.
    const point=(i,edge)=>field.evaluate((n,[i,edge])=>{
      const box=n.createValueRange(i,i+1).getClientRects()[0];
      return [box.left+(edge?.5:box.width/2),box.top+box.height/2];
    },[i,edge]);
    async function drag(value,start,end,to){
      await put(field,value,start,end);
      const from=await point(start+1),target=typeof to==='number'?await point(to,true):to;
      await page.mouse.move(...from);
      await page.mouse.down();
      await page.mouse.move(from[0]+8,from[1]+2,{steps:3});
      await page.mouse.move(...target,{steps:5});
      await page.mouse.up();
    }
    for(const [value,start,end,to,after] of [
      ['one two\nthree four\nfive',0,3,14,[' two\nthree onefour\nfive',11,14]],
      ['one two\nthree four\nfive',14,18,4,['one fourtwo\nthree \nfive',4,8]],
      // The hidden syntax goes with its label.
      ['**one** two\n- three\n\nfive',2,5,21,[' two\n- three\n\n**one**five',14,21]],
      // Half of a label leaves the other half formatted.
      ['ab **cdef** gh\n\nend',7,14,16,['ab **cd**\n\nef ghend',11,16]],
      // A selection dropped on itself stays.
      ['one two\nthree',0,7,4,['one two\nthree',0,7]],
    ]){
      await drag(value,start,end,to);
      const label=JSON.stringify([value,start,to]);
      if(after[0]!==value){
        expect(await state(field),label).toEqual(after);
        await page.keyboard.press('ControlOrMeta+z');
        expect(await state(field),label+' undone').toEqual([value,start,end]);
      }else expect((await state(field))[0],label).toBe(value);
    }
    expect(await page.getByTestId('proposals').textContent()).toStartWith(' deleteByDrag insertFromDrop');
    // Another field takes the text in the browser's own way.
    const box=await page.getByLabel('Other').boundingBox();
    await drag('one two\nthree',0,3,[box.x+9,box.y+9]);
    expect(await page.getByLabel('Other').inputValue()).toBe('one');
    expect((await state(field))[0]).toBe(' two\nthree');
    await page.getByRole('button',{name:'Refuse'}).evaluate(n=>n.click());
    await drag('one two\nthree',0,3,10);
    expect((await state(field))[0]).toBe('one two\nthree');
  }),30000);

test.each(engines)('%s: a deletion without a direction takes its own range and joins no lines',engine=>
  withPage(engine,notes,async page=>{
    const field=await editor(page);
    const remove=(type,range)=>field.evaluate((n,[type,range])=>{
      const event=new InputEvent('beforeinput',{bubbles:true,cancelable:true,inputType:type});
      // Not every browser constructs an event of every type.
      Object.defineProperty(event,'inputType',{value:type});
      Object.defineProperty(event,'getTargetRanges',{value:()=>range?[n.createValueRange(...range)]:[]});
      return !n.dispatchEvent(event);
    },[type,range]);
    for(const type of ['deleteByDrag','deleteEntireSoftLine']){
      await put(field,'one\ntwo',3);
      expect(await remove(type)).toBe(true);
      expect(await state(field)).toEqual(['one\ntwo',3,3]);
    }
    expect(await remove('deleteEntireSoftLine',[0,3])).toBe(true);
    expect(await state(field)).toEqual(['\ntwo',0,0]);
    expect(await remove('deleteEntireSoftLine',[0,0])).toBe(true);
    expect((await state(field))[0]).toBe('\ntwo');
  }),30000);

test.each(engines)('%s: a quoted line without text shows its bars in place of its markers',engine=>
  withPage(engine,notes,async page=>{
    const field=await editor(page);
    const lines=()=>field.evaluate(n=>[...n.children].map(line=>
      [line.getAttribute('data-exact-quote'),line.textContent,getComputedStyle(line).backgroundImage.includes('gradient')]));
    await put(field,'> a\n>\n> b\n\n> > c\n> > \n> > d\n>',0);
    expect(await lines()).toEqual([['1','a\n',true],['1','\n',true],['1','b\n',true],[null,'\n',false],
      ['2','c\n',true],['2','\n',true],['2','d\n',true],['1','',true]]);
    // The bar has no gap between the lines.
    const edges=await field.evaluate(n=>[...n.children].slice(0,3).map(line=>line.getBoundingClientRect()).map(b=>[b.top,b.bottom]));
    expect([edges[1][0],edges[2][0]]).toEqual([edges[0][1],edges[1][1]]);
    expect(edges[1][1]-edges[1][0]).toBe(edges[0][1]-edges[0][0]);
    // A field can hold nothing else.
    for(const [value,bars] of [['>','1'],['> > ','2'],['>    >','2']]){
      await put(field,value,0);
      expect(await lines(),value).toEqual([[bars,'',true]]);
    }
    // Source in a block of code keeps its sign.
    await put(field,'```\n>\n```',0);
    expect((await lines())[1]).toEqual([null,'>\n',false]);
    for(const [value,start,keys,after] of [
      ['> a\n>\n> b',5,['c'],['> a\n>c\n> b',6,6]],
      ['> a\n>\n> b',5,['Backspace'],['> a\n\n> b',4,4]],
      ['> a\n> > \n> b',8,['Backspace'],['> a\n>\n> b',5,5]],
      ['> > ',4,['Backspace'],['>',1,1]],
      ['>',1,['c'],['>c',2,2]],
      ['> a\n>\n> b',3,['Delete'],['> a\n> b',3,3]],
      ['> a\n>\n> b',8,['Backspace'],['> a\n> b',4,4]],
      ['> a\n>\n> b',3,['ArrowDown','c'],['> a\n>c\n> b',6,6]],
      ['> a\n>\n> b',9,['ArrowUp','c'],['> a\n>c\n> b',6,6]],
    ]){
      await put(field,value,start);
      for(const key of keys)await page.keyboard.press(key);
      expect((await state(field)).slice(0,2),JSON.stringify([value,start,keys])).toEqual(after.slice(0,2));
    }
  }),30000);

test.each(engines)('%s: a selection across a table reads as its copied text',engine=>
  withPage(engine,notes,async page=>{
    const field=await editor(page),table=page.getByTestId('table');
    await put(field,'Before\n\n| a one | b |\n|---|---|\n| c | **d** x |\n| e | f |\nafter it\n\nlast\n\n```\ncode\n\n```\n| g |\n|---|',0);
    await table.locator('td').first().waitFor();
    for(const [from,i,to,j,text] of [
      ['a one',2,'b',1,'one\tb'],
      ['a one',2,'d',1,'one\tb\nc\td'],
      ['b',0,'f',1,'b\nc\td x\ne\tf'],
      ['e',0,'after',3,'e\tf\naft'],
      ['Before',3,'a one',3,'ore\na o'],
      ['a one',0,'a one',3,'a o'],
      ['b',0,'last',2,'b\nc\td x\ne\tf\nafter it\n\nla'],
      // The block of code ends with a line break.
      ['code',0,'g',1,'code\ng'],
    ])for(const backward of [false,true]){
      const own=await table.evaluate((n,[from,i,to,j,backward])=>{
        const texts=document.createTreeWalker(n,NodeFilter.SHOW_TEXT),found=[];
        while(texts.nextNode())found.push(texts.currentNode);
        const at=start=>found.find(node=>node.data.startsWith(start));
        const points=[at(from),i,at(to),j];
        getSelection().setBaseAndExtent(...(backward?[...points.slice(2),...points.slice(0,2)]:points));
        return getSelection().toString();
      },[from,i,to,j,backward]);
      expect(own).toBe(text);
      await page.waitForFunction(text=>document.querySelector('[data-testid=picked]').textContent===text,text);
    }
  }),30000);

const ranges=`component App:
  state shown = true
  state note = ""
  state line = ""
  state styled = ""
  state ticks = 0
  state latest: TextRange? = none
  state saved: TextRange? = none
  state locked = false
  state hidden = false
  mutation result as shape RangeResult
  action remember(range: TextRange):
    latest = some(range)
  action save:
    saved = latest
  action check:
    match saved:
      some(range):
        send result = commitTextRange(range=range, replacement=none)
      none:
        ticks = ticks
  action insert(words: string):
    match saved:
      some(range):
        send result = commitTextRange(range=range, replacement=some(words))
      none:
        ticks = ticks
  action convert(start: number, reading: string?):
    match saved:
      some(range):
        send result = commitTextRange(range=range, start=start, end=range.end, replacement=reading)
      none:
        ticks = ticks
  action rewrite:
    note = "tan blue"
  action toggle:
    shown = !shown
  action lock:
    locked = !locked
  action hide:
    hidden = !hidden
  action cover:
    showModal("cover")
  action uncover:
    close("cover")
  action tick:
    ticks = ticks + 1
  task clock mount:
    every(50, tick)
  view:
    column:
      if shown:
        textarea aria-label="Note" bind=note selectionchange=remember maxlength=9 readonly=locked display=(hidden ? "none" : "block")
        input aria-label="Line" bind=line selectionchange=remember
        textarea aria-label="Styled" markup="markdown" bind=styled selectionchange=remember
      button "Save" press=save
      button "Check" press=check
      button "Insert" press=insert("green\\nsea")
      button "Remove" press=insert("")
      button "Preview" press=convert(3, none)
      button "Outside" press=convert(5, none)
      button "Fraction" press=convert(3.5, none)
      button "Convert" press=convert(3, some("きょう"))
      button "Rewrite" press=rewrite
      button "Toggle" press=toggle
      button "Lock" press=lock
      button "Hide" press=hide
      button "Cover" press=cover
      dialog id="cover" aria-label="Cover":
        button "Close" press=uncover
      text ticks.toString() testId="ticks"
      text \`\${latest?.start ?? -1}-\${latest?.end ?? -1}\` testId="latest"
      text \`\${result?.status ?? "none"} \${result?.range?.start ?? -1}-\${result?.range?.end ?? -1}\` testId="result"
`;
test.each(engines)('%s: a saved range is checked against the live text and replaced with one Undo',engine=>
  withPage(engine,ranges,async page=>{
    const shows=(id,text)=>page.waitForFunction(([id,text])=>
      document.querySelector('[data-testid='+id+']').textContent===text,[id,text]);
    // A click by script leaves the focus where it is.
    const press=name=>page.getByRole('button',{name,exact:true,includeHidden:true}).evaluate(n=>n.click());
    const count=()=>page.getByTestId('ticks').textContent().then(Number);
    async function save(name,value,start,end){
      const field=page.getByLabel(name);
      // Assigning the value already puts the caret at the end. Move it to trigger selectionchange.
      await put(field,value,0);
      await shows('latest','0-0');
      await field.evaluate((n,[a,b])=>n.setSelectionRange(a,b),[start,end]);
      await shows('latest',start+'-'+end);
      await press('Save');
      return field;
    }
    for(const name of ['Note','Styled']){
      const field=await save(name,'red blue',0,3);
      const before=await count();
      await page.waitForFunction(before=>Number(document.querySelector('[data-testid=ticks]').textContent)>before,before);
      await field.evaluate(n=>n.blur());
      await press('Check');
      await shows('result','current 0-3');
      // The field keeps its text, its selection and the focus of the page.
      expect(await field.evaluate(n=>[n.value,document.activeElement===n])).toEqual(['red blue',false]);
      // The same length, and then the same text again.
      await field.focus();
      await page.keyboard.type('tan');
      await press('Insert');
      await shows('result','stale -1--1');
      expect((await state(field))[0]).toBe('tan blue');
      await save(name,'red blue',0,3);
      await page.keyboard.type('r');
      await page.keyboard.press('ControlOrMeta+z');
      expect((await state(field))[0]).toBe('red blue');
      await press('Check');
      await shows('result','stale -1--1');

      await save(name,'red blue',0,3);
      await press('Insert');
      await shows('result','applied 0-9');
      expect(await state(field)).toEqual(['green\nsea blue',9,9]);
      await field.focus();
      await page.keyboard.press('ControlOrMeta+z');
      expect((await state(field))[0]).toBe('red blue');
      // Another selection stays on its text.
      await save(name,'red blue',0,4);
      await field.evaluate(n=>n.setSelectionRange(5,8));
      await shows('latest','5-8');
      await press('Remove');
      await shows('result','applied 0-0');
      expect(await state(field)).toEqual(['blue',1,4]);
      await page.keyboard.press('ControlOrMeta+z');
      expect((await state(field))[0]).toBe('red blue');
    }
    const kana=await save('Note','今日と今日',4,5);
    for(const invalid of ['Outside','Fraction']){
      await press('Preview');
      await shows('result','current 3-5');
      await press(invalid);
      await shows('result','invalid -1--1');
    }
    expect(await state(kana)).toEqual(['今日と今日',4,5]);
    await press('Convert');
    await shows('result','applied 3-6');
    expect(await kana.inputValue()).toBe('今日ときょう');
    await page.keyboard.press('ControlOrMeta+z');
    expect(await kana.inputValue()).toBe('今日と今日');
    await press('Convert');
    await shows('result','stale -1--1');
    expect(await kana.inputValue()).toBe('今日と今日');

    const line=await save('Line','a 😀 b',2,4);
    await page.getByLabel('Note').focus();
    await press('Insert');
    await shows('result','applied 2-10');
    expect(await line.inputValue()).toBe('a greensea b');
    expect(await page.evaluate(()=>document.activeElement.ariaLabel)).toBe('Note');
    await save('Line','a 😀 b',3,4);
    await press('Insert');
    await shows('result','invalid -1--1');

    const note=await save('Note','red blue',0,3);
    if(engine==='chromium'){
      // Marked text stays, and the composition ends the range.
      const cdp=await page.context().newCDPSession(page);
      await cdp.send('Input.imeSetComposition',{text:'に',selectionStart:1,selectionEnd:1});
      await press('Insert');
      await shows('result','composing -1--1');
      expect(await note.inputValue()).toBe('に blue');
      await cdp.send('Input.insertText',{text:'red'});
      expect(await note.inputValue()).toBe('red blue');
      await press('Insert');
      await shows('result','stale -1--1');
      // Nor does a replacement end the composition of another field. A check needs no focus.
      await save('Note','red blue',0,3);
      await line.focus();
      await cdp.send('Input.imeSetComposition',{text:'に',selectionStart:1,selectionEnd:1});
      await press('Check');
      await shows('result','current 0-3');
      await press('Insert');
      await shows('result','composing -1--1');
      expect(await page.evaluate(()=>document.activeElement.ariaLabel)).toBe('Line');
      await cdp.send('Input.insertText',{text:'日'});
      expect(await line.inputValue()).toContain('日');
      expect(await line.inputValue()).not.toContain('に');
      await press('Check');
      await shows('result','current 0-3');
    }
    await press('Lock');
    await press('Insert');
    await shows('result','readonly -1--1');
    await press('Lock');
    await press('Check');
    await shows('result','current 0-3');
    // A person can reach neither a field behind a modal dialog nor a hidden one.
    const cover=page.getByRole('dialog');
    for(const [away,back,shown,gone] of [['Cover','Close',cover],['Hide','Hide',undefined,note]]){
      await press(away);
      await shown?.waitFor();
      await gone?.waitFor({state:'hidden'});
      await press('Check');
      await shows('result','readonly -1--1');
      await press(back);
      await shown?.waitFor({state:'hidden'});
      await gone?.waitFor();
      await press('Check');
      await shows('result','current 0-3');
    }
    // The app writes text of the same length.
    await press('Rewrite');
    await press('Check');
    await shows('result','stale -1--1');
    // A new field with the same text.
    await save('Note','red blue',0,3);
    await press('Toggle');
    await note.waitFor({state:'detached'});
    await press('Toggle');
    await note.waitFor();
    expect(await note.inputValue()).toBe('red blue');
    await press('Check');
    await shows('result','stale -1--1');
  }),30000);

const draft='markup="markdown" bind=body -exact-block-handles=true height=120';
const handled=`component App:
  state body = "First\\n\\nSecond"
  state open = true
  state heard = 0
  action hear(key: string):
    heard = heard + 1
  action pick(e: InputEvent):
    heard = heard
  action reveal:
    showPopover("menu", source="reveal")
  view:
    column:
      button "Box" commandfor="box" command="show-modal"
      button "Menu" id="reveal" press=reveal
      text heard.toString() testId="heard"
      column inert=true:
        textarea aria-label="Behind" ${draft}
        dialog id="box" aria-label="Box" keydown=hear:
          text \`\${body.length}\` testId="length"
          input aria-label="Title"
          textarea aria-label="Boxed" ${draft} selectionchange=pick
          if body.startsWith("Second"):
            text "Moved"
      column id="menu" popover="auto" data-ui-focus-cycle="true" aria-label="Menu":
        input aria-label="Filter"
        textarea aria-label="Draft" ${draft}
      input aria-label="Outside"
`;
test.each(engines)('%s: a block handle works in a dialog over an inert page and in a popover',engine=>
  withPage(engine,handled,async page=>{
    const focused=()=>page.evaluate(()=>document.activeElement.ariaLabel);
    const handles=()=>page.locator('button[aria-label="Move block"]').count();
    const tab=async(...names)=>{
      for(const [key,name] of names){
        await page.keyboard.press(key);
        expect(await focused()).toBe(name);
      }
    };
    const caret=(field,at)=>field.evaluate((n,at)=>{n.focus();n.setSelectionRange(at,at);},at);
    // Playwright takes every element below \`inert\` for a disabled one.
    const click=async node=>{
      const box=await node.boundingBox();
      await page.mouse.click(box.x+box.width/2,box.y+box.height/2);
    };
    const boxed=page.locator('[aria-label=Boxed]'),handle=page.locator('button[aria-label="Move block"]');
    await page.getByText('First').first().waitFor();
    await page.getByRole('button',{name:'Box'}).click();
    await caret(boxed,1);
    await handle.waitFor();
    // The dialog redraws while the menu is open, and the menu stays.
    await click(handle);
    await click(page.locator('[role=menuitem]',{hasText:'down'}));
    expect(await boxed.evaluate(n=>n.value)).toBe('Second\n\nFirst');
    await page.getByText('Moved',{exact:true}).waitFor();
    expect(await handle.isVisible()).toBe(true);
    // Dragged over the first block again.
    const from=await handle.boundingBox(),top=await boxed.boundingBox();
    await page.mouse.move(from.x+12,from.y+12);
    await page.mouse.down();
    await page.mouse.move(from.x+40,top.y+3,{steps:8});
    await page.mouse.up();
    expect(await boxed.evaluate(n=>n.value)).toBe('First\n\nSecond');
    await caret(boxed,1);
    const heard=await page.getByTestId('heard').textContent();
    await tab(['Tab','Move block'],['Shift+Tab','Boxed'],['Tab','Move block'],['ArrowDown',null]);
    // Escape closes the menu alone, and the dialog hears no key of the handle.
    await tab(['Escape','Move block']);
    expect(await page.locator('#box').evaluate(n=>n.open)).toBe(true);
    expect(await page.getByTestId('heard').textContent()).toBe(String(Number(heard)+2));
    await page.keyboard.press('Escape');
    expect(await page.locator('#box').evaluate(n=>n.open)).toBe(false);
    await until(async()=>await handles()===0,'removed handle');

    await page.getByRole('button',{name:'Menu'}).click();
    const field=page.getByLabel('Draft');
    await caret(field,1);
    await tab(['Tab','Move block'],['Tab','Filter'],['Tab','Draft'],['Tab','Move block'],['Shift+Tab','Draft'],['Shift+Tab','Filter']);
    await caret(field,1);
    await handle.click();
    await page.getByRole('menuitem',{name:'Move block down'}).click();
    expect(await field.evaluate(n=>[n.value,n.closest('[popover]').matches(':popover-open')])).toEqual(['Second\n\nFirst',true]);
    // The host can remove the controls with the same DOM operation as any other element.
    expect(await handle.evaluate(button=>{
      const panel=button.parentElement,status=panel.parentElement.querySelector('[role=status]');
      panel.remove();
      status.remove();
      return panel.isConnected||status.isConnected;
    })).toBe(false);
    await handle.waitFor();
    await page.keyboard.press('Escape');
    await until(async()=>await handles()===0,'removed handle');
  }),30000);

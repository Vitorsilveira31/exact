import {expect, test} from 'bun:test';
import {mkdtempSync, readFileSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {site} from './adoption/sites.mjs';

export function gridSelection(engines, cli) {
test.each(engines)('%s: one Markdown source selection across a preview with an app-drawn grid',async engine=>{
  const app=mkdtempSync(join(tmpdir(),'exact-selection-')),out=join(app,'site');
  const first='🌊 **Before**',last='**After**.';
  const grid='```ui:grid columns=2\n[Runs](ref:page/d3)\n[Failures](ref:page/d4)\n[Notes](ref:page/d5)\n```';
  const source=first+'\n\n'+grid+'\n\n'+last,start=first.length+2,end=start+grid.length;
  let browser;
  try{
    writeFileSync(join(app,'app.json'),JSON.stringify({name:'Review',app:{name:'Review',id:'dev.exact.review'},
      data:['markdown-source'],web_live_markdown:true}));
    writeFileSync(join(app,'app.contract'),`
component App:
  state first = ${JSON.stringify(first)}
  state grid = ${JSON.stringify(grid)}
  state selected = ""
  state presses = 0
  state clears = 0
  state stale = false
  derive source = first + "\\n\\n" + (grid == "" ? "" : grid + "\\n\\n") + "**After**."
  action pick(s: Selection):
    selected = s.start.toString() + "/" + s.end.toString() + " " + s.text
    clears = clears + (s.start == s.end ? 1 : 0)
  action openCard:
    presses = presses + 1
  action mismatch:
    stale = !stale
  action replace:
    first = first == "**Start**" ? "__Start__" : first
    grid = "[New](ref:page/new)"
  action remove:
    first = "**Start**"
    grid = ""
  view:
    column gap=16:
      column gap=16 user-select="text" data-markdown-source=source selectionchange=pick:
        text first testId="before" markup="markdown"
        if grid != "":
          column data-markdown-source=(stale ? "other" : grid) display="grid" grid-template-columns="1fr 1fr":
            text "Renamed" testId="card"
            text "Page not available"
            button "Open" press=openCard
        text "**After**." markup="markdown" testId="after"
      text selected testId="quote"
      text presses.toString() testId="presses"
      text clears.toString() testId="clears"
      button "Mismatch" press=mismatch
      button "Replace" press=replace
      button "Remove" press=remove
`);
    const built=Bun.spawnSync([cli,'--static-web','build',app,'--out',out,'--json']);
    expect(built.exitCode,built.stdout.toString().slice(0,1200)).toBe(0);
    for(const host of ['ios','macos','android','linux']){
      const check=Bun.spawnSync([cli,'check',host,'--json'],{cwd:app});
      expect(check.exitCode).toBe(1);
      const finding=JSON.parse(check.stdout).findings.find(d=>d.message.includes('selectionchange'));
      expect(finding?.message).toContain('data-markdown-source');
      expect(finding?.range?.file).toBe('app.contract');
    }
    const file=join(app,'app.contract');
    const contract=readFileSync(file,'utf8');
    for(const attr of ['', 'data-markdown-source=true']){
      writeFileSync(file,contract.replace('data-markdown-source=source',attr));
      const check=Bun.spawnSync([cli,'check','web','--json'],{cwd:app});
      expect(check.exitCode).toBe(1);
      expect(JSON.parse(check.stdout).findings.some(d=>d.message.includes('data-markdown-source'))).toBe(true);
    }
    browser=await suiteBrowser(engine);
    const page=await browser.newPage({viewport:{width:402,height:800}});
    page.setDefaultTimeout(5000);
    await page.goto('file://'+join(out,'index.html'));
    const before=page.getByTestId('before').locator('span').last();
    const card=page.getByTestId('card'),after=page.getByTestId('after').locator('span').first();
    const point=(locator,i)=>locator.evaluate((node,i)=>{
      const range=document.createRange();
      range.setStart(node.firstChild,i);
      range.collapse(true);
      const rect=range.getBoundingClientRect();
      return [rect.left,rect.top+rect.height/2];
    },i);
    async function drag(from,to,lo,hi,doc=source){
      await page.evaluate(()=>getSelection().removeAllRanges());
      const a=await point(...from),b=await point(...to);
      await page.mouse.move(...a);
      await page.mouse.down();
      await page.mouse.move(...b);
      await page.mouse.up();
      await quote(lo+'/'+hi+' '+doc.slice(lo,hi));
    }
    const quote=expected=>page.waitForFunction(text=>document.querySelector('[data-testid=quote]').textContent===text,expected);
    const press=name=>page.getByRole('button',{name}).evaluate(n=>n.click());
    const clears=()=>page.getByTestId('clears').textContent();
    await before.waitFor();
    const edges=await page.evaluate(async()=>{
      const preview=document.querySelector('[data-exact-selection]');
      const [first,card,last]=preview.children;
      const head=last.querySelector('span').firstChild;
      const tail=first.lastElementChild.firstChild;
      const end=card.querySelector('button');
      preview.insertBefore(document.createComment('gap'),card);
      const quotes=[],quote=()=>document.querySelector('[data-testid=quote]').textContent;
      const changed=async from=>{
        for(let i=0;quote()===from&&i<100;i++)await new Promise(requestAnimationFrame);
        return quote();
      };
      for(const [a,i,b,j] of [
        [end,end.childNodes.length,head,3],[tail,2,card.firstChild.firstChild,0],
        [tail,tail.length,head,0],[first,first.childNodes.length,last,0],
        [preview,2,preview,3],[preview,3,head,3],
      ]){
        const none=quote();
        getSelection().setBaseAndExtent(a,i,b,j);
        quotes.push(await changed(none));
        // WebKit reports no change between two ranges that select the same things.
        getSelection().removeAllRanges();
        await changed(quotes.at(-1));
      }
      return quotes;
    });
    const block=start+'/'+end+' '+grid;
    const suffix=(end+2)+'/'+(end+7)+' **Aft';
    expect(edges).toEqual([suffix,'7/13 fore**',block,block,block,suffix]);
    await drag([before,2],[after,3],7,end+7);
    await page.evaluate(()=>getSelection().collapseToStart());
    await quote('0/0 ');
    await drag([card,3],[before,2],7,end);
    await press('Mismatch');
    await quote('0/0 ');
    const empty=await clears();
    await card.evaluate(async n=>{
      for(const i of [2,3]){
        const changed=new Promise(resolve=>document.addEventListener('selectionchange',resolve,{once:true}));
        getSelection().setBaseAndExtent(n.firstChild,0,n.firstChild,i);
        await changed;
      }
    });
    expect(await clears()).toBe(empty);
    await press('Mismatch');
    await drag([after,3],[before,2],7,end+7);
    await drag([card,1],[card,5],start,end);
    await page.getByRole('button',{name:'Open'}).click();
    expect(await page.getByTestId('presses').textContent()).toBe('1');
    await quote(start+'/'+end+' '+grid);
    await drag([before,2],[after,3],7,end+7);
    await press('Replace');
    await quote('0/0 ');
    const replacement=first+'\n\n[New](ref:page/new)\n\n**After**.';
    await drag([card,1],[after,3],start,replacement.length-5,replacement);
    await press('Remove');
    await quote('0/0 ');
    const pos=replacement.replace(first,'**Start**').indexOf('fte');
    for(const sync of [false,true]){
      await drag([before,1],[after,3],3,16,'**Start**\n\n**After**.');
      const count=await clears();
      await page.getByRole('button',{name:'Replace'}).evaluate((button,sync)=>{
        button.click();
        const last=document.querySelector('[data-testid=after] span').firstChild;
        getSelection().setBaseAndExtent(last,1,last,4);
        if(sync)document.dispatchEvent(new Event('selectionchange'));
      },sync);
      await quote(pos+'/'+(pos+3)+' fte');
      expect(await clears()).toBe(count);
      await press(sync?'Mismatch':'Remove');
      await quote('0/0 ');
    }
  }finally{
    await browser?.close();
    rmSync(app,{recursive:true,force:true});
  }
},30000);
}

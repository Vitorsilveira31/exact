import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';

export async function mockSheet(page) {
  const fixture=readFileSync('../apps/sheet/Market.tsv','utf8');
  await page.addInitScript(fixture=>{
    window.showOpenFilePicker=async({multiple})=>{
      if (multiple) throw Error('Expected a single table');
      const data=window.table||{name:'Market.tsv',text:fixture};
      return [{getFile:async()=>new File([data.text],data.name)}];
    };
    Object.defineProperty(navigator,'clipboard',{value:{writeText:async s=>{window.copied=s;}}});
    const urls=new Map();
    URL.createObjectURL=blob=>{ const key='blob:mock-'+urls.size; urls.set(key,blob); return key; };
    URL.revokeObjectURL=key=>urls.delete(key);
    HTMLAnchorElement.prototype.click=function(){
      const data=urls.get(this.href);
      if (!data) throw Error('Expected local TSV blob');
      window.saved={name:this.download,text:data.text()};
    };
  },fixture);
}

export async function trySheet(page,id,capture) {
  const tap=name=>id(name).click();
  const value=(cell,text)=>id('value-'+cell).filter({hasText:new RegExp('^'+text+'$')}).waitFor();
  const open=()=>page.getByRole('button',{name:'Open table…'}).click();
  await page.evaluate(()=>window.table={name:'large.tsv',text:'x'.repeat(65537)});
  await open();
  await page.getByRole('alert').filter({hasText:'64 KiB'}).waitFor();
  await page.evaluate(()=>window.table={name:'bad.csv',text:Uint8Array.of(255)});
  await open();
  await page.getByRole('alert').filter({hasText:'UTF-8'}).waitFor();
  await page.getByRole('button',{name:'Stock.tsv'}).click();
  await value('A2','Mug');
  await tap('A2');
  await page.keyboard.press('End');
  await value('G6','00088');
  assert.equal(await id('address').innerText(),'G6');
  await page.reload();
  await open();
  await value('D2','126');
  await value('D3','72');
  await capture();
  await tap('B2');
  await tap('edit-cell');
  assert.equal(await id('draft').inputValue(),'36');
  await id('draft').fill('42');
  await id('draft').press('Control+Enter');
  await value('D2','147');
  await tap('undo');
  await value('D2','126');
  await tap('redo');
  await value('D2','147');
  await tap('toggle');
  // The virtual grid repaints on the next animation frame.
  await id('value-D2').filter({hasText:/^=B2\*C2$/}).waitFor();
  await tap('toggle');
  await value('D2','147');
  await tap('B2');
  await id('C2').click({modifiers:['Shift']});
  await tap('copy');
  assert.equal(await page.evaluate(()=>window.copied.trimEnd()),'42\t3.5');
  await id('find').fill('D3');
  await tap('go-to');
  assert.equal(await id('address').innerText(),'D3');
  await tap('export');
  const saved=await page.evaluate(async()=>[window.saved.name,await window.saved.text]);
  assert.equal(saved[0],'Table.tsv');
  assert.match(saved[1],/Coffee\t42\t3\.5\t=B2\*C2/);
  await capture();
  await page.evaluate(()=>dispatchEvent(new Event('beforeunload',{cancelable:true})));
  await tap('keep');

  await page.reload();
  await page.evaluate(()=>window.table={name:'sample.csv',text:'Item,Value\nB,3\nC,2\nA,1\n'});
  await open();
  await value('B2','3');
  await tap('B2');
  await id('B4').click({modifiers:['Shift']});
  await tap('sort');
  await tap('ascending');
  await value('B2','1');
  await value('A2','A');
  await capture();
  await page.reload();
  await page.getByRole('button',{name:'New blank table'}).click();
  await id('A1').waitFor();
  await tap('A1');
  await id('draft').fill('2\t=A1*3');
  await tap('apply');
  await value('B1','6');
}

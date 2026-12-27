import assert from 'node:assert/strict';

export async function mockFiles(page) {
  await page.addInitScript(()=>{
    window.pickers=[];
    Object.defineProperty(navigator,'clipboard',{value:{writeText:async s=>{window.copied=s;}}});
    window.showDirectoryPicker=async options=>{
      window.pickers.push(options);
      if (window.pickers.length===1) throw new DOMException('Cancel','AbortError');
      const directory=(name,children)=>({kind:'directory',name,async *values(){ yield* children; }});
      const entry=(name,data)=>({
        kind:'file',name,getFile:async()=>new File([data],name,{lastModified:946684800000}),
      });
      const image=document.createElement('canvas');
      image.width=4; image.height=3;
      image.getContext('2d').fillRect(0,0,3,2);
      const png=await new Promise(resolve=>image.toBlob(resolve));
      return directory('Demo',[
        directory('0 child',[entry('child.txt','inside')]),
        entry('a.md','Title\r\n**Owl** 🦉\n<img src="/forbidden">\rOWL'),
        entry('b.txt','snow'),
        entry('c.txt','x'.repeat(12289)),
        entry('d.txt',Uint8Array.from([255])),
        entry('e.txt','\0'),
        entry('f.png',png),entry('g.png',png),
        ...Array.from({length:132},(_,i)=>entry('item-'+String(i).padStart(3,'0')+'.dat','')),
      ]);
    };
  });
}

export async function tryFiles(page,id,capture) {
  const tap=name=>id(name).click();
  const row=name=>id('entries').getByText(name,{exact:true});
  const choose=()=>page.getByRole('button',{name:'Choose folder…'}).click();
  await choose();
  await page.getByText('Cannot open this folder',{exact:true}).waitFor();
  await tap('refresh');
  await choose();
  await row('0 child').waitFor();
  assert.equal(await page.getByRole('menu').count(),0);
  assert.deepEqual(await page.evaluate(()=>window.pickers),[{mode:'read'},{mode:'read'}]);
  assert(await id('entries').getByRole('listitem').count()<128);
  await capture();

  await row('0 child').click();
  await row('child.txt').waitFor();
  await tap('back');
  await row('a.md').click();
  await row('b.txt').click({modifiers:['Control']});
  assert.equal(await id('range-count').innerText(),'2 selected on this page');
  await tap('copy-range');
  assert.equal(await page.evaluate(()=>window.copied),'a.md\nb.txt');
  await tap('clear-range');
  await row('a.md').click({button:'right'});
  await page.getByRole('menu').getByText('Preview',{exact:true}).click();
  await id('content').filter({hasText:'Owl'}).waitFor();
  const drag=await id('drag-text').evaluate(link=>{
    const dataTransfer=new DataTransfer();
    link.dispatchEvent(new DragEvent('dragstart',{bubbles:true,dataTransfer}));
    return [dataTransfer.types,dataTransfer.getData('text/plain')];
  });
  assert.deepEqual(drag[0],['text/plain']);
  assert.match(drag[1],/\*\*Owl\*\*/);
  await tap('expand');
  await tap('format');
  assert.equal(await id('content').locator('strong').innerText(),'Owl');
  assert.equal(await id('content').locator('img').count(),0);
  await tap('copy-text');
  assert((await page.evaluate(()=>window.copied)).includes('**Owl**'));
  await capture();
  await tap('expand');
  await row('c.txt').click();
  await tap('preview');
  await id('preview-error').waitFor();

  await id('filter').fill('owl');
  await tap('find-text');
  await id('scope').filter({hasText:'1 hit · 3 skipped'}).waitFor();
  await row('a.md').click();
  await tap('preview');
  await id('preview-match').filter({hasText:'1 of 2 · Line 2'}).waitFor();
  await tap('expand');
  await id('match-position').filter({hasText:'1 of 2 · Line 2'}).waitFor();
  await tap('next-line');
  assert.equal(await id('match-position').innerText(),'2 of 2 · Line 4');
  await tap('expand');
  await tap('end-search');
  await row('f.png').waitFor();
  await id('filter').fill('');
  await tap('photos');
  await id('thumb-0').evaluate(img=>img.decode());
  await tap('preview');
  await id('dimensions').filter({hasText:'4 × 3'}).waitFor();
  await tap('expand');
  await id('photo').evaluate(img=>img.decode());
  assert.match(await id('photo').getAttribute('src'),/^blob:/);
  await tap('next-photo');
  await id('detail').filter({hasText:'g.png'}).waitFor();
  await capture();
  await tap('collapse');
  await tap('selection');
  await tap('next');
  await row('item-131.dat').waitFor();
  await tap('previous');
  await tap('all-names');
  await id('names').waitFor();
  await page.keyboard.press('End');
  await id('current-name').filter({hasText:'item-131.dat'}).waitFor();
  await tap('show-name');
  await row('item-131.dat').waitFor();
}

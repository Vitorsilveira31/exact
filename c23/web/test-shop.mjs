import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

// The Rust publisher requests the same local examples the C build embeds.
export function shopResponse(route, url) {
  if (url.pathname!=='/api') return route.fulfill({status:204});
  const {operationName,variables} = route.request().postDataJSON();
  const page = 1 + Number(variables.after?.split('-').at(-1) || 0)/24;
  const name = {
    Home:'home', CollectionProducts:'collection-'+page, Search:'search-'+page,
    Product:variables.handle==='hearthline-jacket' ? 'product-hearthline' : 'product-missing',
    CartCreate:'cart-create', CartLinesAdd:'cart-add',
  }[operationName];
  if (!name) return route.abort();
  return route.fulfill({
    json:JSON.parse(readFileSync('../apps/shop/data/'+name+'.json','utf8')),
    headers:{'access-control-allow-origin':'*'},
  });
}

export async function tryShop(page,find,capture,variant) {
  const id=name=>find(name).filter({visible:true});
  const tap=name=>id(name).click();
  const label=(name,hasText)=>id(name).filter({hasText}).waitFor();
  await label('best-seller-0','Breakwater Jacket');
  await tap('collection-chip-0');
  await label('product-card-0','Hearthline Jacket');
  await capture();
  await tap('tab-cart');
  await label('cart-empty','Your cart is empty');
  await capture();
  await tap('start-shopping');
  await label('best-seller-0','Breakwater Jacket');
  assert.equal(await id('tab-home').getAttribute('aria-selected'),'true');
  await tap('tab-search');
  const code=page.getByRole('textbox',{name:'Enter item code'});
  await code.waitFor();
  await capture();
  await code.fill('  jkt-12  ');
  await code.press('Enter');
  await label('search-result-0','Hearthline Jacket');
  assert.equal(await id('search-input').inputValue(),'JKT-12');
  // The reference server returns the same catalog page for the item code
  // and the text query. The result count alone can belong to the first one.
  const query = id('search-input');
  if (variant==='reference') {
    const [reply] = await Promise.all([
      page.waitForResponse(response=>response.url()==='https://shop.example/api' &&
        response.request().method()==='POST' && response.request().postDataJSON().variables.query==='Jacket'),
      query.fill('Jacket'),
    ]);
    await reply.finished();
  } else await query.fill('Jacket');
  await label('search-count','81 results');
  await id('search-result-1').waitFor();
  await query.blur();
  // The offline catalog has URLs but no photos. Wait for the visible
  // results to finish loading their fallback thumbnails.
  await page.waitForFunction(()=>[...document.querySelectorAll('[data-testid="search-results"] img')].every(img=>{
    const rect=img.getBoundingClientRect();
    return img.complete || !rect.width || rect.bottom<=0 || rect.top>=innerHeight;
  }));
  await capture();
  await tap('search-result-0');
  await label('product-title','Hearthline Jacket');
  assert.equal(await id('tabs').count(),0);
  await capture();
  if (variant==='reference') {
    await tap('add-to-cart');
    await id('cart-badge').waitFor();
    await tap('tab-cart');
    await id('cart-line-0').waitFor();
    await capture();
    return;
  }
  const carousel=id('product-carousel');
  await carousel.evaluate(el=>{
    el.scrollLeft=el.scrollWidth;
    return new Promise(done=>requestAnimationFrame(()=>requestAnimationFrame(()=>done())));
  });
  assert.equal(await carousel.evaluate(el=>getComputedStyle(el.nextElementSibling.lastElementChild.firstElementChild).backgroundColor),
    'rgb(28, 27, 25)');
  await tap('option-Finish-Slate');
  await label('option-label-Finish','Slate');
  await tap('option-Finish-Fern');
  await label('option-label-Finish','Fern');
  await tap('add-to-cart');
  await label('cart-badge','1');
  await tap('tab-cart');
  await label('cart-line-0','Hearthline Jacket');
  await label('cart-subtotal','$123.58');
  await capture();
  assert.equal(await id('checkout').getAttribute('href'),null);
  assert.equal(await id('checkout').getAttribute('aria-disabled'),'true');
  const url=page.url();
  await id('checkout').evaluate(link=>link.click());
  assert.equal(page.url(),url);
  await tap('qty-inc-0');
  await label('qty-0','2');
  await label('cart-subtotal','$247.16');
  await tap('qty-dec-0');
  await label('qty-0','1');
  await tap('qty-dec-0');
  await label('cart-empty','Your cart is empty');

  // The original fixture holds four pages of 24, 24, 24 and 12 products.
  await tap('start-shopping');
  await tap('collection-chip-0');
  await label('product-card-0','Hearthline Jacket');
  for (let attempt=0;attempt<16 && !await id('product-card-83').count();attempt++)
    await id('product-grid').evaluate(el=>{
      el.scrollTop=el.scrollHeight;
      return new Promise(done=>requestAnimationFrame(()=>requestAnimationFrame(()=>done())));
    });
  await id('product-card-83').waitFor();
  assert(await id('product-grid').getByRole('listitem').count()<42);
}

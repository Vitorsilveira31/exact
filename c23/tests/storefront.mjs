import assert from 'node:assert/strict';

export async function storefront(get,page) {
  const posts=[];
  await page.route('https://storefront.example/api/*',route=>{
    const request=route.request();
    const endpoint=new URL(request.url()).pathname;
    posts.push([request.method(),endpoint,request.postDataJSON()]);
    return route.fulfill({json:{ok:true,message:'Received '+posts.length},
      headers:{'Access-Control-Allow-Origin':'*'}});
  });
  assert.equal(await page.title(),'Storefront Home');
  await get('vip-input').fill('guest@storefront.example');
  await get('vip-submit').click();
  await get('vip-status').filter({hasText:'Received 1'}).waitFor();
  assert.equal(await get('vip-input').inputValue(),'');
  await get('nav-order').click();
  assert.equal(await page.title(),'Order Online');
  await get('cat-pizzas').click();
  assert.equal(await get('menu-card').count(),4);
  await get('customize-btn').first().click();
  assert.equal(await get('modal-title').textContent(),'Margherita');
  await get('modal-extra').click();
  assert.equal(await get('modal-add').textContent(),'Add (2450)');
  await get('modal-add').click();
  assert.equal(await get('cart-total').textContent(),'Total: 2700');
  await get('checkout-name').fill('Casey');
  await get('checkout-submit').click();
  await get('order-status').filter({hasText:'Received 2'}).waitFor();
  assert.deepEqual(posts,[
    ['POST','/api/vip',{email:'guest@storefront.example'}],
    ['POST','/api/order',{name:'Casey',totalCents:2700}]
  ]);
  await get('nav-catering').click();
  await get('faq-toggle').click();
  assert.ok(await get('faq-answer').isVisible());
  await get('nav-about').click();
  assert.equal(await get('about-copy').textContent(),'Baked fresh daily since 2018.');
}

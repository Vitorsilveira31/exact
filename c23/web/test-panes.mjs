import assert from 'node:assert/strict';

export async function tryCheck(page,capture) {
  const ref=page.frameLocator('#reference iframe');
  const form=page.frameLocator('#form iframe');
  const click=text=>page.getByRole('button',{name:text,exact:true}).click();
  const status=text=>page.getByText(text,{exact:true}).waitFor();
  await form.locator('#name').waitFor();
  await click('Type Maple');
  await status('Typed');
  assert.equal(await form.locator('#name').inputValue(),'Maple');
  assert.equal(await ref.locator('#name').inputValue(),'');
  await click('Preview');
  await status('Clicked');
  await status('Label updated');
  await click('Read result');
  await status('Plant · Maple');
  assert.equal(await ref.locator('#result').innerText(),'No label yet');
  await capture();
}

export async function tryReading(page,capture) {
  const button=name=>page.getByRole('button',{name,exact:true});
  const click=name=>button(name).click();
  const text=name=>page.getByText(name,{exact:true}).first().waitFor();
  const article=page.locator('#article iframe:visible').contentFrame();
  await article.getByText('Salt marsh',{exact:true}).waitFor();
  await click('Focus article');
  assert(await page.evaluate(()=>document.activeElement.localName==='iframe'));
  await article.getByRole('link').click();
  await article.getByText('Rocky shore',{exact:true}).waitFor();
  await article.getByRole('link').click();
  await article.getByText('Salt marsh',{exact:true}).waitFor();
  await click('Back');
  await article.getByText('Rocky shore',{exact:true}).waitFor();
  await click('Forward');
  await article.getByText('Salt marsh',{exact:true}).waitFor();
  await click('Close tab');
  await page.getByLabel('Find').fill('grass');
  await page.getByLabel('Find').press('Enter');
  await text('Match found');
  await click('Compare snapshot');
  await text('Snapshot. Compare again to return to the live article.');
  assert(await page.getByAltText('Article snapshot').evaluate(el=>el.naturalWidth>0));
  await capture();
  await click('Compare snapshot');
  await text('Live article');
  await click('Show or hide');
  await text('Article hidden');
  await click('Show or hide');
  await text('Article visible');
  await click('Toggle inspection');
  await text('Web Inspector enabled');
  await click('Toggle inspection');
  await text('Web Inspector disabled');
  await click('Float or dock');
  await text('Article floating');
  await click('Float or dock');
  await text('Article docked');
  await click('New tab');
  await page.locator('#article iframe').nth(1).waitFor();
  await click('Close tab');
}

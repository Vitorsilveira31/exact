import assert from 'node:assert/strict';

export async function trySdui(page,id,capture,server) {
  const button=name=>page.getByRole('button',{name,exact:true}).click();
  const revision=(section,version,clicks)=>page.getByText(
    'Section: '+section+' | Server revision: v'+version+' | Server action clicks: '+clicks,{exact:true}).waitFor();
  await revision('overview',1,0);
  await id('island-draft').fill('local draft');
  await id('island-counter-btn').click();
  await button('Server Action (+1)');
  await revision('overview',2,1);
  await button('Refresh X3RS Screen');
  await revision('overview',3,1);
  await button('Test Unknown Component Fallback');
  await page.getByText(/Fallback: FutureChartV9 is unknown/).waitFor();
  await button('Hide Unknown Component');
  await revision('overview',5,1);
  // Each stream has its own last published snapshot.
  for (const section of ['finance','study']) {
    await id('section-'+section).click();
    await revision(section,1,0);
  }
  assert.equal(await id('island-draft').inputValue(),'local draft');
  assert.equal(await id('island-counter-btn').innerText(),'Local clicks: 1');
  await capture();
  await id('x3rs-meta').evaluate(el=>el.scrollIntoView({block:'start'}));
  await capture();

  await id('nav-widgets').click();
  await id('mortgage-meta').filter({hasText:'X3WD binary frame'}).waitFor();
  const mortgage=id('mortgage-body');
  const loan=mortgage.getByText(/^Loan amount:/);
  const initial=await loan.innerText();
  await mortgage.getByRole('slider').first().press('End');
  assert.notEqual(await loan.innerText(),initial);
  await mortgage.locator('svg').first().waitFor();
  await id('math-rendered').locator('math').waitFor();
  await id('diagram-rendered').locator('svg').waitFor();
  await capture();
  for (const name of [/^A:/,/^B:/,/^A:/]) await id('quiz-body').getByRole('button',{name}).click();
  await page.getByText('Quiz complete! Final score: 3/3').waitFor();
  await button('Emit Score WidgetEvent');
  await id('quiz-event-log').filter({hasText:/action=submit_quiz_score.*"score":3/}).waitFor();
  await capture();

  await id('nav-artifacts').click();
  await id('artifact-status').filter({hasText:'Live sandbox iframes: 0'}).waitFor();
  await capture();
  if (server) {
    // The upstream page forbids opening frames. Keep testing the
    // independent, network-free srcdoc implementation below.
    assert((await id('artifact-status').innerText()).endsWith(server.sandbox));
    await id('artifact-origin-probe-btn').click();
    const log=await id('artifact-log').innerText();
    for (const label of ['same-origin','plaintext-http','blob-url','about-blank'])
      assert(log.includes(label+': REFUSED'),log);
    return;
  }
  await id('artifact-open-btn').click();
  const iframe=page.locator('iframe');
  assert.equal(await iframe.getAttribute('sandbox'),'allow-scripts');
  assert.equal(await iframe.getAttribute('referrerpolicy'),'no-referrer');
  assert.equal(await iframe.getAttribute('src'),null);
  assert.match(await iframe.getAttribute('srcdoc'),/connect-src 'none'/);
  const content=page.frameLocator('iframe');
  await content.locator('#btn-boost').click();
  assert.equal(await content.locator('#btn-jail').count(),0);
  await content.locator('#btn-event').click();
  await id('artifact-log').filter({hasText:'artifact_checkpoint'}).waitFor();
  await capture();
  await id('artifact-close-btn').click();
  await iframe.waitFor({state:'detached'});
  await id('artifact-open-btn').click();
  await iframe.waitFor();
  await id('nav-home').click();
  await iframe.waitFor({state:'detached'});
  await revision('overview',5,1);
}

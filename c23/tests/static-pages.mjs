// The original fixture publishes a root, two articles and a fallback.
// Use the same zero-script requirement as web/tests/static_data_pages.rs.
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
const app = '../apps/web-fixture/static-blog/';
const articles = JSON.parse(readFileSync(app+'articles.json'));
execFileSync('make',['-s','web','APP='+app+'app.contract'],{stdio:'inherit'});
function page(file, title) {
  const html = readFileSync('build/web/'+file,'utf8');
  if (process.argv[2]) assert.equal(html,readFileSync(process.argv[2]+'/'+file,'utf8'),file);
  assert.ok(!html.includes('<script'),file);
  assert.ok(html.includes('<title>'+title+'</title>'),file);
  return html;
}
const home = page('index.html','Static Blog Fixture');
assert.ok(page('404.html','Missing').includes('Page missing'));
for (const {slug,title,summary} of articles) {
  const path = 'articles/'+slug;
  assert.ok(home.includes('href="/'+path+'"') && home.includes(title));
  const html = page(path+'/index.html',title);
  assert.ok(html.includes('content="'+summary+'"'));
  assert.ok(!html.includes('Static Blog Fixture'));
  assert.ok(html.includes('href="/"') && html.includes('Back home'));
  assert.ok(html.includes('<h2'));
  if (slug==='layout-solvers') assert.match(html,/font-weight:700;?">flex</);
  else assert.match(html,/font-style:italic;?">explicit</);
}
console.log('static pages: home, two Markdown articles and 404 published without scripts');

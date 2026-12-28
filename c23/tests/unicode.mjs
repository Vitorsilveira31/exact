// Edit the upstream hint, then exercise the extra expressions and the
// three rounds of edits from web/src/expr_tests/grapheme_tests.rs.
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {readFileSync,writeFileSync,mkdirSync} from 'node:fs';
import {checkWeb} from './contract-reference.mjs';
import {contractPixels} from './contract-pixels.mjs';
import {chromium} from 'playwright-core';

const app='../apps/web-fixture/expr/graphemes.contract';
const extra=[
  'firstGraphemes(word, (shown - 2) * 1.9) testId="fraction"',
  'firstGraphemes(word, (shown - 1) / (shown - 1) * -1) testId="none"',
  'word.normalize() testId="nfc"',
  'word.normalize("NFKD") testId="nfkd"',
  'word.normalize("NFD") testId="nfd"',
  'word.normalize("NFKC") testId="nfkc"',
  'foldAccents(word) testId="fold"',
  'graphemes(word).map(g => `${g.index}:${g.segment.length}:${isIdeographic(g.segment)}`).join(" ") testId="parts"'
];
const dir='build/unicode';
mkdirSync(dir,{recursive:true});
const extended=dir+'/app.contract';
writeFileSync(extended,readFileSync(app,'utf8').replace('      button',
  extra.map(line=>'      text '+line+'\n').join('')+'      button'));

const words=['がく','か\u3099く','👩‍💻A','','🇯🇵🇫🇷🇮','👨‍👩‍👧‍👦👍🏽','\u1112\u1161\u11ab글','क्षि‍क',
  'e\u0301\u0302x','plain','ｶﾞ ﬁ Å','葛\u{e0100}か\u3099𠮷葛','Việt ßøł 한\u0301'];
const segmenter=new Intl.Segmenter('en');
async function run(page,snapshot,all) {
  const get=id=>page.getByTestId(id);
  await get('word').waitFor();
  const cases=all?words:['がく','👩‍💻A'];
  for(let shown=1;shown<=(all?3:2);shown++) {
    if(shown>1) await get('more').click();
    for(const [i,word] of cases.entries()) {
      await get('word').fill(word);
      const parts=Array.from(segmenter.segment(word));
      const hint=n=>parts.slice(0,Math.max(0,Math.trunc(n))).map(g=>g.segment).join('');
      const expected={hint:hint(shown)};
      if(all) Object.assign(expected,{
        fraction:hint((shown-2)*1.9),none:'',
        nfc:word.normalize(),nfkd:word.normalize('NFKD'),
        nfd:word.normalize('NFD'),nfkc:word.normalize('NFKC'),
        fold:word.replace(/[^\uac00-\ud7a3]+/g,s=>s.normalize('NFD').replace(/\p{Mn}/gu,'')),
        parts:parts.map(g=>[g.index,g.segment.length,/\p{Ideographic}/u.test(g.segment)].join(':')).join(' ')
      });
      const actual=await page.evaluate(ids=>Object.fromEntries(ids.map(id=>
        [id,document.querySelector('[data-testid="'+id+'"]')?.textContent])),Object.keys(expected));
      assert.deepEqual(actual,expected,'shown '+shown+' input '+word);
      if (snapshot) await snapshot(shown+'-'+i);
    }
  }
}

for(const file of [app,extended]) {
  const compare=process.argv.includes('--compare');
  const rust=compare&&checkWeb(process.env.RUST_EXACT,file,true);
  if(compare) assert.ok(rust.accepted,'Rust refused '+file);
  execFileSync('make',['-s','web','APP='+file],{stdio:'inherit'});
  const body=readFileSync('build/web/index.html');
  const all=file===extended;
  if (compare) {
    const pixels=await contractPixels();
    try {
      await pixels.compare(all?'unicode':'graphemes',rust.html,body,rust.assets,null,
        (page,snapshot)=>run(page,snapshot,all));
    } finally {await pixels.close();}
  } else {
    const browser=await chromium.launch({executablePath:process.env.CHROMIUM_PATH});
    try {
      const page=await browser.newPage();
      await page.route('**/*',route=>route.fulfill({contentType:'text/html',body}));
      await page.goto('https://unicode.invalid/');
      await run(page,null,all);
    } finally {await browser.close();}
  }
  console.log('PASS '+file+(compare?(all?' 40 PNG':' 5 PNG'):''));
}

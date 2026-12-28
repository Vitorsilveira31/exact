import { test, expect } from 'bun:test';
import { readdirSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { suiteBrowser } from '../../../tools/browser/launch.mjs';

const sheetApp = `routes nav:
  home "/" Home:
    settings "/settings" modal detents="medium,large" Settings
component App:
  view:
    main navigationKey=top(nav).id.toString() width="100%" height="100%":
      outlet
component Home:
  view:
    column position="absolute" inset=0 overflow="auto" testId="list":
      text "List" height=1100 flex-shrink=0
      link "Open settings" href=path("settings")
      text "End" height=400 flex-shrink=0
component Settings:
  view:
`;
const sheetSource = sheetApp + `    column position="absolute" inset=0 testId="sheet":
      header:
        text "Settings" role="heading" aria-level=1
      link "Back" href=path("home")
`;

export function registerRoutedForms(build, visit) {
  const config = {name:'Results', app:{id:'dev.exact.results', name:'Results'}, web_routes:{client_shell:true}};
  const shell = {'app.json':JSON.stringify(config)};
  function open(name, source, dev, inputs, run, file = 'index.html') {
    const {result, out} = build(name, source, dev, inputs);
    expect(result.exitCode, result.stdout.toString()).toBe(0);
    return visit(readFileSync(join(out, file), 'utf8'), run,
      path => path.startsWith('/assets/') ? new Response(Bun.file(join(out, path))) : undefined);
  }

  test('a lone file input reports one choice on each tab in release', async () => {
    const source = `routes nav:
  tab home "/"
  tab other "/other"
component App:
  state names = ""
  action receive(files: Picked[]):
    match first(files)
      case some(file)
        names = names + file.name
      case none
  action follow(url: string):
    nav = go(nav, url)
  view:
    main navigate=follow navigationKey=top(nav).id.toString():
      link "Other" href="/other"
      text top(nav).name testId="route"
      input type="file" aria-label="Files" input=receive
      text names testId="names"
`;
    const {result,out} = build('routed-files',source,false,{
      'app.json':JSON.stringify({app:config.app,modules:['app-sources']}),
      'modules/web/index.mjs':`export const implementation = () => ({
        pickFiles: files => Array.from(files, f => ({path:'picked',name:f.name,type:f.type,size:f.size})),
      });`,
    });
    expect(result.exitCode,result.stdout.toString()).toBe(0);
    await visit(readFileSync(join(out,'index.html'),'utf8'), async (page,url) => {
      await page.goto(url.href);
      const pick = name => page.getByLabel('Files').setInputFiles({name,mimeType:'text/plain',buffer:Buffer.from('abc')});
      const names = page.getByTestId('names');
      await pick('a.txt');
      await names.filter({hasText:'a.txt'}).waitFor();
      await page.getByText('Other').click();
      await page.getByTestId('route').filter({hasText:'other'}).waitFor();
      await pick('b.txt');
      await names.filter({hasText:'b.txt'}).waitFor();
      expect(await names.textContent()).toBe('a.txtb.txt');
    }, path => path.startsWith('/exact-') ? new Response(Bun.file(join(out,path))) : undefined);
  });

  test('an inspector route is the same page as a modal one', () => {
    const page = word => {
      const {result,out} = build(`sheet-${word}`, sheetSource.replace(' modal ', ` ${word} `), false);
      expect(result.exitCode, result.stdout.toString()).toBe(0);
      return readFileSync(join(out,'index.html'),'utf8');
    };
    const modal = page('modal');
    expect(modal).toContain('data-route-sheet');
    expect(page('inspector')).toBe(modal);
  });

  for (const engine of ['chromium','webkit','firefox']) {
    test(`a route alone presents a sheet in ${engine}`, async () => {
      const {result,out} = build(`sheet-${engine}`, sheetSource, false, shell);
      expect(result.exitCode, result.stdout.toString()).toBe(0);
      const host = engine === 'chromium' ? undefined : await suiteBrowser(engine);
      try {
        await visit(readFileSync(join(out,'index.html'),'utf8'), async (page,url) => {
          const resize = (width,height=823) => page.setViewportSize({width,height});
          await resize(412);
          await page.goto(url.href);
          const link = page.getByRole('link',{name:'Open settings'});
          const list = page.getByTestId('list');
          const dialog = page.getByRole('dialog',{name:'Settings'});
          const offset = () => list.evaluate(node => node.scrollTop);
          await link.scrollIntoViewIfNeeded();
          const before = await offset();
          expect(before).toBeGreaterThan(0);
          // Safari gives a clicked link no focus to return to.
          await (engine === 'webkit' ? link.press('Enter') : link.click());
          const pane = page.getByTestId('sheet');
          expect((await pane.boundingBox()).height).toBeCloseTo(411.5, 1);
          expect(await dialog.getAttribute('aria-modal')).toBe('true');
          expect(await list.getAttribute('inert')).toBe('');
          await page.waitForSelector('[role=dialog]:focus-within');
          await page.keyboard.press('Escape');
          await page.waitForURL(url.href);
          await page.waitForSelector('a:focus');
          expect(await offset()).toBe(before);
          if (engine !== 'chromium') return;
          await link.click();
          const handle = dialog.getByRole('button',{name:'Resize'});
          await handle.click();
          expect((await dialog.boundingBox()).height).toBe(811);
          const box = await handle.boundingBox();
          await page.mouse.move(box.x+10,box.y+10);
          await page.mouse.down();
          await page.mouse.move(box.x+10,box.y+110);
          expect((await dialog.boundingBox()).height).toBe(711);
          await page.mouse.move(box.x+10,box.y+360);
          await page.mouse.up();
          expect((await dialog.boundingBox()).height).toBe(411.5);
          await resize(1200);
          const card = await dialog.boundingBox();
          expect(card.width).toBe(560);
          expect(card.x).toBe(320);
          expect(card.y*2+card.height).toBe(823);
          await page.mouse.click(10,10);
          await page.waitForURL(url.href);
          await resize(412,400);
          await link.click();
          expect((await dialog.boundingBox()).height).toBe(200);
          await page.reload();
          expect((await pane.boundingBox()).height).toBe(400);
          expect(await page.getByRole('dialog').count()).toBe(0);
          await page.getByRole('link',{name:'Back'}).click();
          await page.waitForURL(url.href);
        },path => path.startsWith('/assets/') ? new Response(Bun.file(join(out,path))) : undefined, host);
      } finally {
        await host?.close();
      }
    });
  }

  for (const key of ['e.id', 'e.id.toString()']) {
    test(`a retained sheet closes and reopens with its tab (key=${key})`, async () => {
      const source = `routes nav:
  tab home "/":
    settings "/settings" modal detents="medium,large"
  tab other "/other"
component App:
  action show:
    nav = push(nav, "/settings")
  action follow(url: string):
    nav = go(nav, url)
  action pick(name: string):
    nav = select(nav, name)
  view:
    main navigationKey=top(nav).id.toString() navigationBack="back" navigate=follow:
      button "Open settings" press=show
      button "Return" press=pick("home")
      for tab in nav.tabs key=tab.name:
        for e in tab.stack key=${key}:
          if e.name == "settings":
            SettingsSheet(routeKey=e.id.toString(), onOther=pick)
component SettingsSheet(routeKey: string, onOther: action(string)):
  view:
    column navigationKey=routeKey testId="sheet":
      button "Other" press=onOther("other")
`;
      await open('retained-' + key, source, false, shell, async (page,url) => {
        await page.setViewportSize({width:412,height:823});
        await page.goto(url.href);
        await page.getByText('Open settings').click();
        const dialog = page.getByRole('dialog',{name:'settings'});
        await dialog.getByRole('button',{name:'Resize'}).click();
        await dialog.getByText('Other').click();
        await page.waitForURL('**/other');
        const pane = page.getByTestId('sheet');
        expect(await pane.locator('[data-sheet-resize]').count()).toBe(1);
        expect(await pane.evaluate(n => n.open)).toBe(false);
        expect(await pane.isVisible()).toBe(false);
        await page.getByText('Return').click();
        await page.waitForSelector('dialog:modal');
        expect((await dialog.boundingBox()).height).toBe(811);
        await dialog.getByRole('button',{name:'Resize'}).click();
        expect((await dialog.boundingBox()).height).toBe(411.5);
      });
    });
  }

  test('a sheet rests at heights in points and in percent', async () => {
    const source = sheetSource.replace('medium,large', '120 45% large');
    await open('sheet-heights',source,false,shell,async (page,url) => {
      await page.setViewportSize({width:412,height:800});
      await page.goto(url.href);
      await page.getByText('Open settings').click();
      const dialog = page.getByRole('dialog',{name:'Settings'});
      for (const height of [120,360,788]) {
        expect((await dialog.boundingBox()).height).toBe(height);
        await dialog.getByRole('button',{name:'Resize'}).click();
      }
      await page.setViewportSize({width:840,height:800});
      expect((await dialog.boundingBox()).height).toBe(720);
    });
  });

  const lookup = `routes nav:
  reader "/":
    lookup "/lookup" modal detents="large 120 medium" undimmed="120"
component App:
  state offer = "all"
  state note = ""
  action look:
    nav = push(nav, "/lookup")
  action choose(value: string):
    offer = value
  action write(value: string):
    note = value
  view:
    main navigationKey=top(nav).id.toString() navigationBack="back" width="100%" height="100%":
      for e in stack(nav) key=e.id:
        if e.name == "reader":
          column navigationKey=e.id.toString() testId="reader":
            button "Look up" press=look
        else:
          column navigationKey=e.id.toString() navigationPresentation="modal" navigationDetent=(offer == "tall" ? "medium large" : (offer == "peek" ? "120" : "120 medium large")) testId="sheet":
            input value=note input=write aria-label="Note"
            button "Edit" press=choose("tall")
            button "Peek" press=choose("peek")
            button "Done" press=choose("all")
            column height=1200 flex-shrink=0:
              text "Definition"
`;
  for (const dev of [false,true]) {
    test(`a page limits the heights of its open sheet (dev=${dev})`, async () => {
      await open(`sheet-limit-${dev}`,lookup,dev,shell,async (page,url) => {
        await page.setViewportSize({width:412,height:823});
        await page.goto(url.href);
        await page.getByText('Look up').click();
        const dialog = page.getByRole('dialog');
        const height = async () => (await dialog.boundingBox()).height;
        const press = name => dialog.getByText(name,{exact:true}).evaluate(node => node.click());
        const resize = dialog.getByRole('button',{name:'Resize'});
        expect(await height()).toBe(811);
        await resize.click();
        expect(await height()).toBe(120);
        await dialog.getByLabel('Note').fill('Duo');
        await dialog.evaluate(node => { node.scrollTop = 60; window.sheet = node; });

        await press('Edit');
        expect(await height()).toBe(411.5);
        expect(await page.getByTestId('reader').getAttribute('inert')).toBe('');
        await press('Done');
        expect(await height()).toBe(411.5);
        expect(await dialog.evaluate(node => [node === window.sheet,node.scrollTop,node.open])).toEqual([true,60,true]);
        expect(await dialog.getByLabel('Note').inputValue()).toBe('Duo');

        // The handle follows the heights that are left, also when they change under a finger.
        await dialog.evaluate(node => { node.scrollTop = 0; });
        const drag = async (name,to) => {
          const box = await resize.boundingBox();
          await page.mouse.move(box.x+10,box.y+10);
          await page.mouse.down();
          await page.mouse.move(box.x+10,to);
          if (name) await press(name);
          else await page.mouse.up();
        };
        await drag('',800);
        expect(await height()).toBe(120);
        await press('Edit');
        await drag('',800);
        expect(await height()).toBe(411.5);
        await drag('Peek',300);
        expect(await height()).toBe(120);
        await page.mouse.up();
        expect(await height()).toBe(120);
        expect(await resize.count()).toBe(0);
        await press('Done');
        expect(await height()).toBe(120);
        await resize.click();
        expect(await height()).toBe(411.5);

        await page.setViewportSize({width:840,height:823});
        const card = await dialog.boundingBox();
        await press('Peek');
        expect(await dialog.boundingBox()).toEqual(card);

        await page.reload();
        expect(await page.getByTestId('sheet').boundingBox()).toMatchObject({x:0,y:0,width:840});
        expect(await page.getByRole('button',{name:'Resize'}).count()).toBe(0);
      });
    });
  }

  test('an outlet page limits its sheet, and other sheets have no trace of it', async () => {
    const source = sheetApp.replace('component Settings:\n  view:\n', `component Settings:
  state editing = false
  action edit:
    editing = true
  view:
    column navigationDetent=(editing ? "large" : "medium large"):
      button "Edit" press=edit
`);
    await open('sheet-limit-outlet',source,false,shell,async (page,url) => {
      await page.setViewportSize({width:412,height:823});
      await page.goto(url.href);
      await page.getByText('Open settings').click();
      const dialog = page.getByRole('dialog');
      expect((await dialog.boundingBox()).height).toBe(411.5);
      await dialog.getByText('Edit').click();
      expect((await dialog.boundingBox()).height).toBe(811);
    });
    const files = (name,text) => {
      const {result,out} = build(name,text,false,shell);
      expect(result.exitCode, result.stdout.toString()).toBe(0);
      return readdirSync(join(out,'assets')).map(file => readFileSync(join(out,'assets',file),'utf8')).join();
    };
    expect(files('sheet-limited',source)).toContain('routeLimit');
    expect(files('sheet-unlimited',sheetSource)).not.toContain('routeLimit');
  });

  test('a page that computes its presentation keeps its own height', async () => {
    const source = lookup.replace('modal detents', 'MODE detents').replace('navigationPresentation="modal"','navigationPresentation=SHOWN')
      .replace('component App:','    plain "/plain" modal detents="medium"\ncomponent App:');
    const cases = [
      ['computed','modal','(e.name == "lookup" ? "modal" : "")'],
      ['compact','modal-on-compact','"modal"'],
    ];
    for (const [name,mode,shown] of cases) {
      await open(`sheet-own-height-${name}`,source.replace('MODE',mode).replace('SHOWN',shown),false,shell,async (page,url) => {
        await page.setViewportSize({width:412,height:823});
        await page.goto(url.href);
        await page.getByText('Look up').click();
        const sheet = page.getByTestId('sheet');
        const press = name => sheet.getByText(name,{exact:true}).evaluate(node => node.click());
        await press('Edit');
        expect((await sheet.boundingBox()).height).toBe(411.5);
        await press('Done');
        expect((await sheet.boundingBox()).height).toBe(811);
      });
    }
  });

  test('a sheet without its first height measures its contents before it opens', async () => {
    const cases = [
      ['fit-content 200 large','200 large'],
      ['120 fit-content large','fit-content large'],
    ];
    for (const [stops,left] of cases) {
      const source = lookup.replace('large 120 medium',stops).replace(' undimmed="120"','')
        .replace(/navigationDetent=\(.*\) testId/, `navigationDetent=(offer == "tall" ? "large" : "${left}") testId`)
        .replace('height=1200','height=300');
      await open(`sheet-fit-${left.split(' ')[0]}`,source,false,shell,async (page,url) => {
        await page.setViewportSize({width:412,height:823});
        await page.goto(url.href);
        await page.getByText('Look up').click();
        const {height} = await page.getByRole('dialog').boundingBox();
        if (left.startsWith('fit')) {
          expect(height).toBeGreaterThan(300);
          expect(height).toBeLessThan(600);
        } else {
          expect(height).toBe(811);
        }
      });
    }
  });

  test('a sheet leaves its fitted height during a drag, and a wide card keeps it', async () => {
    const source = lookup.replace('large 120 medium','fit-content 500 large').replace(' undimmed="120"','')
      .replace(/navigationDetent=\(.*\) testId/, 'navigationDetent=(offer == "tall" ? "500 large" : "fit-content 500 large") testId')
      .replace('height=1200','height=300')
      .replace('column navigationKey=e.id.toString() navigationP','column --tone="red" navigationKey=e.id.toString() navigationP');
    await open('sheet-leaves-fit',source,false,shell,async (page,url) => {
      await page.setViewportSize({width:412,height:823});
      await page.goto(url.href);
      await page.getByText('Look up').click();
      const dialog = page.getByRole('dialog');
      const height = async () => (await dialog.boundingBox()).height;
      const press = name => dialog.getByText(name,{exact:true}).evaluate(node => node.click());
      const fitted = await height();
      expect(fitted).toBeLessThan(450);
      const box = await dialog.getByRole('button',{name:'Resize'}).boundingBox();
      await page.mouse.move(box.x+10,box.y+10);
      await page.mouse.down();
      await page.mouse.move(box.x+10,100);
      expect(await height()).toBeGreaterThan(600);
      await press('Edit');
      expect(await height()).toBe(500);
      await page.mouse.up();
      expect(await height()).toBe(500);

      await page.reload();
      await page.goBack();
      await page.setViewportSize({width:840,height:823});
      await page.getByText('Look up').click();
      const card = await dialog.boundingBox();
      expect(card.height).toBeLessThan(450);
      await press('Edit');
      expect(await dialog.boundingBox()).toEqual(card);
    });
  });

  test('a page names only the heights of its route', () => {
    const {result} = build('sheet-unknown-stop',lookup.replace('"medium large"','"300 large"'),false,shell);
    expect(result.exitCode).not.toBe(0);
    expect(result.stdout.toString()).toContain('names a height that the sheet’s route does not declare');
  });

  test('sheet placement follows direction and width on one visit', async () => {
    const source = sheetSource.replace(' modal ', ' modal -exact-sheet-placement="trailing" ');
    await open('sheet-placement',source,false,shell,async (page,url) => {
      await page.setViewportSize({width:1200,height:823});
      await page.goto(url.href);
      await page.getByRole('link',{name:'Open settings'}).click();
      const dialog = await page.waitForSelector('dialog:modal');
      for (const [dir,x] of [['ltr',608],['rtl',32]]) {
        await page.evaluate(dir => document.documentElement.dir=dir,dir);
        expect((await dialog.boundingBox()).x).toBe(x);
      }
      await page.setViewportSize({width:412,height:823});
      await page.getByRole('button',{name:'Resize'}).click();
      expect((await dialog.boundingBox()).width).toBe(412);
      await page.setViewportSize({width:1200,height:823});
      expect((await dialog.boundingBox()).x).toBe(32);
    });
  });

  test('a text-only sheet keeps its contents when resized', async () => {
    await open('sheet-text',sheetApp + '    text "Details"\n',false,shell,async (page,url) => {
      await page.setViewportSize({width:412,height:823});
      await page.goto(url.href);
      await page.getByText('Open settings').click();
      await page.waitForURL('**/settings');
      const dialog = page.getByRole('dialog',{name:'settings'});
      await dialog.getByRole('button',{name:'Resize'}).click();
      expect(await dialog.textContent()).toBe('Details');
      expect((await dialog.boundingBox()).height).toBe(811);
    });
  });

  test('a sheet keeps its submit form inside the dialog', async () => {
    const source = sheetApp.replace('component Settings:', `component Settings:
  state saved = false
  action save:
    saved = true`) + '    input submit=save aria-label=(saved ? "Saved" : "Draft")\n';
    await open('sheet-submit',source,false,shell,async (page,url) => {
      await page.setViewportSize({width:412,height:823});
      await page.goto(url.href);
      await page.getByText('Open settings').click();
      const dialog = page.locator('dialog:modal');
      const field = dialog.locator('input');
      await field.press('Enter');
      expect(await dialog.evaluate(node => ({
        form:!!node.querySelector('form > input'),
        contents:node.style.display==='contents',
        height:node.getBoundingClientRect().height,
        label:node.querySelector('input').getAttribute('aria-label'),
      }))).toEqual({form:true,contents:false,height:411.5,label:'Saved'});
    });
  });

  for (const form of [false,true]) {
    test(`a sheet keeps its selected height after an edit (form=${form})`, async () => {
      const source = sheetApp.replace('medium,large" Settings',
        form ? 'large,medium" sizing="form" width=640 Settings' : 'medium,large" Settings')
        .replace('component Settings:\n  view:\n', `component Settings:
  state edits = 0
  action edit:
    edits = edits + 1
  view:
    column navigationPresentation="modal"${form ? '' : ' navigationDetent="medium large"'}:
      button "Edit" press=edit
      text edits.toString() testId="edits"
`);
      await open('sheet-edit-' + form,source,false,shell,async (page,url) => {
        await page.setViewportSize({width:412,height:823});
        await page.goto(url.href);
        await page.getByText('Open settings').click();
        const dialog = page.getByRole('dialog');
        await dialog.getByRole('button',{name:'Resize'}).click();
        const height = form ? 411.5 : 811;
        expect((await dialog.boundingBox()).height).toBe(height);
        await dialog.getByText('Edit').click();
        expect(await dialog.getByTestId('edits').textContent()).toBe('1');
        expect((await dialog.boundingBox()).height).toBe(height);
      });
    });
  }

  test('a direct sheet visit stays a page after a guard reply', async () => {
    const source = `type Auth = { ok: bool }
source check() -> Auth:
  origin serving
  url "/check"
` + sheetSource.replace('routes nav:', 'routes nav pending=Waiting:')
      .replace('large" Settings', 'large" Settings\n      when auth.ok else redirect home')
      .replace('component App:', 'component App:\n  resource auth = check() as shape Auth else empty()')
      + 'component Waiting:\n  view:\n    text "Checking"\n';
    await open('sheet-guard-reply',source,false,shell,async (page,url) => {
      await page.setViewportSize({width:412,height:823});
      await page.route('**/check', route => route.fulfill({json:{ok:true}}));
      await page.goto(new URL('/settings',url).href);
      const pane = page.getByTestId('sheet');
      expect((await pane.boundingBox()).height).toBe(823);
      expect(await page.getByRole('dialog').count()).toBe(0);
    });
  });

  test('a sheet that a guard opens instead of the first page is a page', async () => {
    const source = sheetSource.replace('large" Settings', `large" Settings
    locked "/locked" Home
      when "yes" == "no" else redirect settings`);
    await open('sheet-guard-names',source,false,shell,async (page,url) => {
      await page.setViewportSize({width:412,height:823});
      await page.goto(new URL('/locked',url).href);
      await page.waitForURL('**/settings');
      expect((await page.getByTestId('sheet').boundingBox()).height).toBe(823);
      expect(await page.getByRole('dialog').count()).toBe(0);
    });
  });

  test('split routes share sheet stops and omit unused resizing', () => {
    const others = Array.from({length:5}, (_,i) => `    more${i} "/more${i}" Home`).join('\n');
    const source = sheetSource.replace('medium,large" Settings', `medium" Settings
    compact "/compact" modal-on-compact detents="medium,large" Home
${others}`);
    const {result,out} = build('sheet-modules',source,false);
    expect(result.exitCode, result.stdout.toString()).toBe(0);
    const dir = join(out,'regions');
    const modules = readdirSync(dir).map(name => readFileSync(join(dir,name),'utf8'));
    const html = readFileSync(join(out,'index.html'),'utf8');
    expect({
      tables:modules.filter(js => js.includes('const routeSheets=')).length,
      script:modules.some(js => js.includes('routeResize')),
      style:html.includes('[data-sheet-resize]'),
    }).toEqual({tables:1,script:false,style:false});
  });

  test('Escape and backdrop presses ask the fitted sheet to leave', async () => {
    const source = sheetSource.replace('medium,large','fit-content')
      .replace('header:', 'if attempts == 0:')
      .replace('main navigationKey', 'main navigationBack="back" navigationKey')
      .replace('component Settings:', `component Settings:
  state attempts = 0
  action cancel:
    attempts = attempts + 1`)
      .replace('link "Back" href=path("home")', `text attempts.toString() testId="attempts"
      button "Cancel" id="back" press=cancel`);
    await open('guarded-sheet',source,true,shell,async (page,url) => {
      await page.setViewportSize({width:412,height:823});
      await page.goto(url.href);
      await page.getByText('Open settings').click();
      const sheet = page.getByRole('dialog',{name:'Settings'});
      const box = await sheet.boundingBox();
      expect(box.height).toBeLessThan(150);
      expect(box.y+box.height).toBe(823);
      expect(await sheet.getByRole('button',{name:'Resize'}).count()).toBe(0);
      await page.keyboard.press('Escape');
      await page.mouse.click(10,10);
      const renamed = page.getByRole('dialog',{name:'settings',exact:true});
      expect(await renamed.getByTestId('attempts').textContent()).toBe('2');
      expect(await renamed.getAttribute('aria-labelledby')).toBeNull();
    });
  });

  for (const dev of [false, true]) {
    test(`a routed form regains its preferred width (dev=${dev})`, async () => {
      const source = `use Sheet from "./body.contract"
routes nav:
  home "/":
    results "/results" modal sizing="form" width=640 detents="fit-content"
    plain "/plain" modal sizing="form" detents="fit-content"
    page "/page" modal sizing="page" detents="medium,large"
component App:
  state mode = "modal"
  action change(value: string):
    mode = value
  action show(url: string):
    nav = push(nav, url)
  action follow(url: string):
    nav = go(nav, url)
  view:
    main navigationKey=top(nav).id.toString() navigate=follow:
      for entry in stack(nav) key=entry.id:
        if entry.name == "home":
          column navigationKey=entry.id.toString():
            button "Results" press=show("/results")
            button "Plain" press=show("/plain")
            button "Page" press=show("/page")
        else:
          column navigationKey=entry.id.toString() navigationPresentation=mode testId="pane":
            Sheet()
            if entry.name == "results":
              button "Full" press=change("fullscreen")
              button "Clear" press=change("")
              button "Restore" press=change("modal")
`;
      const inputs = {...shell, 'body.contract':readFileSync(join(import.meta.dir,'../dimensions/sheet-stop.contract'),'utf8')};
      await open(`form-width-${dev}`, source, dev, inputs, async (page, url) => {
        const resize = width => page.setViewportSize({width,height:900});
        await resize(1024);
        await page.goto(url.href);
        const dialog = page.getByRole('dialog');
        await page.getByRole('button',{name:'Results'}).click();
        const wide = await dialog.boundingBox();
        expect(wide.width).toBe(640);
        await resize(420);
        const narrow = await dialog.boundingBox();
        expect(narrow.width).toBe(420);
        expect(narrow.height).toBeGreaterThan(wide.height);
        await resize(1024);
        expect(await dialog.boundingBox()).toEqual(wide);
        for (const name of ['Full','Clear']) {
          await page.getByRole('button',{name}).click();
          const pane = page.getByTestId('pane');
          expect(await pane.getAttribute('data-sheet-width')).toBeNull();
          expect(await pane.getAttribute('navigationdetent')).toBeNull();
        }
        await page.getByRole('button',{name:'Restore'}).click();
        expect(await dialog.boundingBox()).toEqual(wide);
        await page.keyboard.press('Escape');
        await page.getByRole('button',{name:'Plain'}).click();
        const plain = await dialog.boundingBox();
        expect(plain.width).toBe(560);
        expect(plain.height).toBe((await page.getByTestId('holder').boundingBox()).height);
        await resize(420);
        expect((await dialog.boundingBox()).width).toBe(420);
        await resize(1024);
        expect(await dialog.boundingBox()).toEqual(plain);
        await page.keyboard.press('Escape');
        await page.getByRole('button',{name:'Page'}).click();
        expect((await dialog.boundingBox()).width).toBe(1024);
      });
    });

    test(`form in a retained tab follows its own visit (dev=${dev})`, async () => {
      const source = `routes nav:
  tab home "/":
    results "/results" modal sizing="form" width=640 detents="fit-content"
  tab other "/other"
component App:
  action show:
    nav = push(nav, "/results")
  action follow(url: string):
    nav = go(nav, url)
  action switchTab:
    nav = select(nav, "other")
  view:
    main navigationKey=top(nav).id.toString() navigationBack="back" navigate=follow:
      button "Open" press=show
      button "Other" press=switchTab
      text top(nav).name testId="top"
      for tab in nav.tabs key=tab.name:
        for e in tab.stack key=e.id:
          if e.name == "results" && nav.tab == "other":
            ResultsSheet(routeKey=e.id.toString())
component ResultsSheet:
  props:
    routeKey: string
  view:
    column navigationKey=routeKey navigationPresentation="modal" testId="results":
      text "Results"
`;
      await open(`tab-form-${dev}`, source, dev, shell, async (page, url) => {
        await page.goto(url.href);
        await page.getByRole('button',{name:'Open'}).click();
        await page.getByRole('button',{name:'Other'}).click();
        expect(await page.getByTestId('top').textContent()).toBe('other');
        const results = page.getByTestId('results');
        expect(await results.getAttribute('data-sheet-width')).toBe('640');
        expect(await results.getAttribute('navigationdetent')).toBe('fit-content');
      });
    });
  }

  for (const tabs of [false,true]) {
    test(`form in a stateless document reads the URL (tabs=${tabs})`, async () => {
      const source = `routes nav:
  ${tabs ? 'tab ' : ''}home "/" render=build:
    results "/results" modal sizing="form" width=640 detents="fit-content" render=build
${tabs ? '  tab other "/other" render=build' : ''}
component App:
  view:
    main navigationKey=top(nav).id.toString() navigationBack="back":
      if top(nav).name == "results":
        Results(keyId=top(nav).id.toString(), query=searchParam(top(nav), "q"))
component Results:
  props:
    keyId: string
    query: string
  view:
    column navigationKey=keyId navigationPresentation="modal":
      text query
`;
      await open(`url-form-${tabs}`, source, false, {}, async (page, url) => {
        const errors = [];
        page.on('pageerror', error => errors.push(error.message));
        await page.goto(new URL('/results?q=Weekly',url).href);
        expect(errors).toEqual([]);
        const dialog = page.getByRole('dialog');
        expect(await dialog.textContent()).toBe('Weekly');
        expect(await dialog.getAttribute('data-sheet-width')).toBe('640');
      }, 'results/index.html');
    });
  }

  test('form in a fixed document reads the top visit', async () => {
    const source = `routes nav:
  home "/" render=build:
    results "/results" modal sizing="form" width=640 detents="fit-content" render=build
type Viewport = { width: number }
component App:
  resource viewport = exactViewport() as shape Viewport
  view:
    main navigationKey=top(nav).id.toString() navigationBack="back":
      if top(nav).name == "results":
        column navigationKey=top(nav).id.toString() navigationPresentation="modal":
          text viewport.width.toString()
`;
    await open('fixed-form', source, false, {}, async (page, url) => {
      const errors = [];
      page.on('pageerror', error => errors.push(error.message));
      await page.setViewportSize({width:1000,height:900});
      const response = await page.goto(new URL('/results',url).href);
      expect(errors).toEqual([]);
      await page.getByText('1000', {exact:true}).waitFor();
      expect(await page.getByRole('dialog').getAttribute('data-sheet-width')).toBe('640');
      expect(await response.text()).not.toContain('stack:[[');
    }, 'results/index.html');
  });
}

import assert from 'node:assert/strict';
import {widgetKeys as upstream} from '../../web/tests/routes/widget-keys.mjs';

// Replay the upstream sequences in fresh documents. Adapt the CDP helpers
// from routes/tab-stops.mjs to the Playwright page used by contract-views.
export async function widgetKeys(check) {
  await check('routes/widgets',async (get,page)=>{
    const node=id=>'document.querySelector(\'[data-testid="'+id+'"]\')';
    const focus=(_,id)=>get(id).evaluate(element=>element.focus());
    const active=p=>p.evaluate(()=>document.activeElement.dataset.testid);
    const settle=p=>p.evaluate(()=>new Promise(done=>requestAnimationFrame(()=>requestAnimationFrame(done))));
    async function key(p,name,id,modifiers=0) {
      const chord=(modifiers & 2?'Control+':'')+(modifiers & 8?'Shift+':'')+name;
      await p.keyboard.press(chord);
      if (id!==undefined) assert.equal(await active(p),id,'focus after '+chord);
    }
    async function canceled(p,name,id,modifiers) {
      // Playwright emits the modifier's own keydown first. Observe only
      // the named key, then check defaultPrevented after it has bubbled.
      await p.evaluate(key=>{
        window.widgetKeyEvent=null;
        function capture(event) {
          if (event.key!==key) return;
          window.widgetKeyEvent=event;
          removeEventListener('keydown',capture,true);
        }
        addEventListener('keydown',capture,true);
      },name);
      await key(p,name,id,modifiers);
      return p.evaluate(()=>window.widgetKeyEvent.defaultPrevented);
    }
    async function walk(p,...ids) {
      await focus(p,ids[0]);
      assert.equal(await active(p),ids[0],'start of Tab walk');
      for (const id of ids.slice(1)) await key(p,'Tab',id);
      for (const id of ids.slice(0,-1).reverse()) await key(p,'Tab',id,8);
    }
    const cases=upstream({node,focus,key,canceled,settle,walk});
    let first=true;
    for (const [name,run] of Object.entries(cases)) {
      if (!first) await page.reload();
      first=false;
      try {
        await run(page);
      } catch (error) {
        throw new Error(name+' — '+error.message,{cause:error});
      }
    }
  },'web/tests');
}

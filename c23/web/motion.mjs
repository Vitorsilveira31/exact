import {readFileSync} from 'node:fs';

// The frame values are data. Never let a string close a rule, a comment
// or the surrounding HTML style element.
function keyframes(ex,read) {
  const groups=new Map();
  for (let i=0;i<ex.ex_frame_count();++i) {
    const name=read(ex.ex_frame_name(i)), key=read(ex.ex_frame_key(i));
    const value=read(ex.ex_frame_value(i)).trim();
    if (!/^[a-z_][\w-]*$/i.test(name) || !/^[a-z][\w-]*$/i.test(key) ||
        !/^[\w .,#%()+-]+$/.test(value) || /(?:url|image-set)\s*\(/i.test(value))
      throw Error('Unsupported keyframe property: '+key);
    if (!groups.has(name)) groups.set(name,new Map());
    const steps=groups.get(name), at=ex.ex_frame_percent(i);
    steps.set(at,(steps.get(at)||'')+key+':'+value+';');
  }
  let css='';
  for (const [name,steps] of groups) {
    css+='@keyframes '+name+'{';
    for (const [stop,props] of steps) css+=stop+'%{'+props+'}';
    css+='}';
  }
  return css;
}

// Select the same template branches as web/src/motion.rs for a single
// document. Keep the browser implementations of layout and exit geometry.
export function template(file,enabled) {
  let text=readFileSync('../web/src/'+file+'.js','utf8');
  for (;;) {
    const next=text.replace(/\/\*([\w.-]+)\{\*\/((?:(?!\/\*[\w.-]+\{\*\/)[\s\S])*?)\/\*\}else\{\*\/((?:(?!\/\*[\w.-]+\{\*\/)[\s\S])*?)\/\*\}\1\*\//g,
      (_,name,yes,no)=>enabled.includes(name) ? yes : no);
    if (next===text) break;
    text=next;
  }
  if (/\/\*[\w.-]+\{\*\//.test(text)) throw Error('Unresolved motion runtime template');
  return text;
}

function layouts() {
  // Use the browser to normalize the shorthand, including ms, s and delays.
  const timings=`new Proxy(Object.create(null),{get(_,value) {
    const style=document.createElement('span').style;
    const spring=value.startsWith('spring:');
    style.transition=spring ? value.slice(7) : value;
    const ms=time=>parseFloat(time)*(time.endsWith('ms')?1:1000);
    const duration=ms(style.transitionDuration), delay=ms(style.transitionDelay);
    if (duration+delay>0) return [duration,delay,style.transitionTimingFunction,spring];
  }})`;
  return template('layout-motion',['page']).replace('/*root*/null','document.body')
    .replace('/*timings*/[]',timings);
}

function exits() {
  // C maintains fixed DOM slots. Capture departing slots before setting
  // display:none, then place inert copies in the new layout. CSS runs the
  // named keyframes and handles the precise easing and fill rules.
  const text=template('exit',['fields','modes']);
  const start=text.indexOf('function patch('), capture=text.indexOf('function captureExit(');
  const play=text.indexOf('function playExit('), stop=text.indexOf('function retireExit(');
  if (!(0<start && start<capture && capture<play && play<stop)) throw Error('Unexpected exit runtime');
  return `const exactExits=(()=>{
    ${text.slice(0,start)}
    ${text.slice(capture,play)}
    ${text.slice(stop)}
    let departing=[];
    return {
      begin(items,ex) {
        departing=[];
        for (const entry of exitCopies) {
          if (ex.ex_visible(entry.key) || !entry.layer.isConnected) retireExit(entry);
          else {
            entry.at=exitPoint(entry.mark=entry.layer);
            entry.layer.remove();
          }
        }
        if (exitMotion.matches || document.hidden) return;
        for (const [key,item] of items.entries()) {
          const animation=item?.old?.attrs['data-exact-exit'];
          if (!animation || animation==='none' || ex.ex_visible(key)) continue;
          const owner=item.el.parentElement;
          if (owner && item.old.style.display!=='none')
            captureExit(item.el,animation,{owner,key},departing);
        }
      },
      end() {
        for (const entry of departing) exitCopies.add(entry);
        placeExits();
        for (const entry of departing) {
          entry.copy.style.animation=entry.effects;
          entry.animations=entry.copy.getAnimations();
          Promise.allSettled(entry.animations.map(a=>a.finished)).then(()=>retireExit(entry));
        }
        departing=[];
      }
    };
  })();\n`;
}

export function motionPlan(ex,read,indices) {
  const styles=new Set();
  for (const i of indices) for(let j=0;j<ex.ex_style_count(i);++j) styles.add(read(ex.ex_style_key(i,j)));
  let css=keyframes(ex,read);
  for (const key of ['scale','opacity','translate','rotate']) {
    if (styles.has('active-'+key))
      css+='[data-exact-active-'+key+']:active{'+key+':var(--exact-active-'+key+')!important}';
  }
  const exit=styles.has('-exact-exit-animation');
  const transitions=styles.has('transition') || styles.has('-exact-layout-transition');
  let before=exit?exits():'';
  if (ex.ex_dialog_bound) {
    before+='function exactBoundClose(n,run){\n'+template('dialog-close',[])+'\n}\n';
    css+='dialog[data-exact-bound]>button:not([data-exact-layout=b]){display:flex;box-sizing:border-box;appearance:auto}';
    if (exit) {
      before+=template('closing-exit',['dialog']).replace('/*root*/null','document.body')+'\n';
      for (const i of indices) if (ex.ex_dialog_bound(i))
        css+='@media(prefers-reduced-motion:no-preference){dialog[data-exact-bound="'+i+'"][data-exact-closing=play]{animation:var(--exact-dialog-exit-'+i+')!important}}';
    }
  }
  return {css,exit,transitions,before,after:styles.has('-exact-layout-transition')?'\n'+layouts():''};
}

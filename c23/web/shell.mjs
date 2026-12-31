// Project the original contract with the same C23/Wasm exports used for events.
// Publish one standalone document. Static text has no script or runtime payload.
import {holdPresses, initialImage} from './early-images.mjs';
import { readFileSync, existsSync, realpathSync } from 'node:fs';
import { createHash } from 'node:crypto';
import { resolve, dirname } from 'node:path';
import {bootWeb,offsetSource} from './boot.mjs';
import {markdownNodes} from './atoms.js';
import {ground} from './ground.js';
import { binding, describe } from './props.js';
import { headReader, metadataTags } from './head.js';
import { browserRoles, usesRolePair } from './roles.mjs';
import { motionPlan, template } from './motion.mjs';
import { widgetKeys } from './widgets.mjs';
import { settingsPlan } from './settings.mjs';
import { viewPlugin, readPlugin } from './local-reads.mjs';
const path = resolve(dirname(process.argv[2]), 'app.json');
const app = existsSync(path) ? JSON.parse(readFileSync(path, 'utf8')) : {};
const title = app.name || app.app?.name || '';
const wasm = readFileSync('build/app.wasm');
const compiled=new WebAssembly.Module(wasm);
const ex=bootWeb(compiled);
const { read } = binding(ex);
ex.ex_init();
const indices = Array.from({ length: ex.ex_count() }, (_, i) => i);
const escape = s => String(s).replaceAll('&', '&amp;').replaceAll('<', '&lt;')
  .replaceAll('>', '&gt;').replaceAll('"', '&quot;');
const tag = i => read(ex.ex_tag(i));
let css = '';
// Contracts may navigate without a keyed outlet, for example to gate a resource.
const routed = !!read(ex.ex_location()) || indices.some(i => !!read(ex.ex_nav_back(i)) || !!read(ex.ex_nav_key(i)));
const sheets = routed && indices.some(i => Array.from({ length: ex.ex_style_count(i) }, (_,j) =>
  read(ex.ex_style_key(i,j)) === 'navigationPresentation').some(Boolean));
const sources = ex.ex_request_count() > 0;
const timers = ex.ex_timer_count() > 0;
const lists = indices.some(i => ex.ex_list_end(i)>0);
const gestureStyles = new Set(indices.flatMap(i => Array.from(
  {length:ex.ex_style_count(i)}, (_,j)=>read(ex.ex_style_key(i,j)))));
const layoutPans = indices.some(i => ex.ex_event_mask(i)&32);
const photoHandles = gestureStyles.has('transformDragFor');
const haptics = gestureStyles.has('-exact-press-haptic');
const gestures = layoutPans || photoHandles || gestureStyles.has('reorderFor') || indices.some(i=>ex.ex_gesture_mask(i));
const taps = gestures && indices.some(i=>ex.ex_gesture_mask(i)&(1<<4));
const identity = Array.from({length: ex.ex_request_count()}, (_, i) => read(ex.ex_request_url(i)))
  .includes('local:processIdentity');
const notes = sources && read(ex.ex_request_url(0))==='https://notes.example/notes';
const flags = readFileSync('build/wasm/app.h','utf8');
// Match the publisher's stable channel per application, including
// anonymous Contracts with just a table of routes.
function sessionKey() {
  if (!ex.ex_session_receive) return null;
  const id=app.app?.id || app.id;
  const hash=createHash('sha256');
  if (id) hash.update('app:'+id);
  else {
    hash.update('routes:');
    const keys=JSON.parse(flags.match(/^#define EX_SESSION_KEYS (.+)$/m)[1]);
    for (const [i,[name,parent]] of keys.entries()) {
      const bytes=Buffer.alloc(4);
      bytes.writeInt32LE(parent);
      hash.update(name+'\0'+read(ex.ex_history_pattern(i))+'\0').update(bytes);
    }
  }
  return 'exact:af:'+hash.digest('hex').slice(0,16);
}
const localReads=JSON.parse(flags.match(/^#define EX_LOCAL_READS (.+)$/m)?.[1] || 'null');
const streams=JSON.parse(flags.match(/^#define EX_EVENT_STREAMS (.+)$/m)?.[1] || 'null');
const frameTasks = ex.ex_timer_frame
  ? Array.from({length:ex.ex_timer_count()}, (_, i) => !!ex.ex_timer_frame(i))
  : false;
const chat = flags.includes('#define EX_LOCAL_CHAT 1');
const history = flags.includes('#define EX_CHAT_HISTORY 1');
const player = flags.includes('#define EX_PLAYER 1');
const book = flags.includes('#define EX_FIELDBOOK 1');
const files = flags.includes('#define EX_FILES 1');
const sheet = flags.includes('#define EX_SHEET 1');
const shop = flags.includes('#define EX_SHOP 1');
const itemEntry = indices.some(i => tag(i)==='item-entry');
const train = flags.includes('#define EX_CALTRAIN 1') && await import('./train-deck.mjs');
const deck = train && flags.includes('#define EX_FRAME_ACK ') && train.bundledDeck(dirname(path));
const duo = flags.includes('#define EX_DUO 1') &&
  (await import('./duo-build.mjs')).guideAssets(dirname(path),flags,ex,read);
const guideList = !!duo && indices.some(i=>tag(i).startsWith('guide-'));
const sdui = flags.includes('#define EX_SDUI 1') && await import('./sdui.mjs');
const connected = !!sdui && sdui.connected;
const artifact = sdui && !connected && sdui.artifactHash(ex);
const serviceNames = new Set(Array.from({length:ex.ex_service_count()},(_,i)=>read(ex.ex_service_name(i))));
const labels = indices.some(i => tag(i)==='item-label');
const camera = indices.some(i => tag(i)==='camera-box') || serviceNames.has('requestCamera');
const pasteboard = serviceNames.has('copyLabel');
const stock = labels || camera || pasteboard || serviceNames.has('tally');
const badge = indices.some(i => tag(i)==='badge-preview');
const frame = indices.some(i => tag(i)==='camera-preview');
const panes = indices.some(i => tag(i)==='check-page' || tag(i)==='article-pane');
const viewer = indices.some(i => tag(i)==='live-video');
const capture = serviceNames.has('captureScreens');
const sentry = serviceNames.has('startReporting');
const dialogs = indices.some(i => tag(i) === 'dialog');
const metadata = indices.some(i => tag(i) === 'head');
const defaultLinks = indices.some(i => tag(i) === 'link' && !read(ex.ex_color(i)));
const grouped = indices.some(i => tag(i)==='list' && Array.from({length:ex.ex_style_count(i)},
  (_,j)=>read(ex.ex_style_key(i,j))).includes('listStyle'));
let kernel;
const schema=()=>kernel??=JSON.parse(readFileSync('../kernel/tables/schema.json','utf8'));
const roles=!duo && !train && (wasm.includes('-exact-') || wasm.includes('LinkText')) ?
  browserRoles(schema().colors,wasm) : null;
const symbols = {};
const alternates=flags.includes('#define EX_CHANGING_IMAGES 1');
const designImages=new Map(JSON.parse(flags.match(/^#define EX_IMAGE_SYMBOLS (.+)$/m)?.[1] || '[]'));
const photos = alternates || indices.some(i => tag(i) === 'image' && !(read(ex.ex_icon(i)) || read(ex.ex_text(i))).startsWith('symbol:'));
const surface = name => indices.some(i => tag(i) === 'canvas' && Array.from({length:ex.ex_style_count(i)},
  (_,j) => read(ex.ex_style_key(i,j)) === 'surface' && read(ex.ex_style_value(i,j)) === name).some(Boolean));
const meter = surface('meter'), terminal = surface('terminal');
const chevron = grouped && indices.some(i=>tag(i)==='link');
if (chevron || indices.some(i => !!read(ex.ex_icon(i)) || tag(i) === 'image')) {
  const { symbols: table, symbolAliases } = schema();
  if (chevron) symbols['symbol:forward-chevron']=table.find(([name])=>name==='forward-chevron')[2];
  const names=new Set(designImages.keys());
  for (const i of indices) {
    const name=read(ex.ex_icon(i)) || (tag(i)==='image' ? read(ex.ex_text(i)) : '');
    if (name.startsWith('symbol:')) names.add(name);
  }
  for (const name of names) {
    const key = name.slice(7);
    if (duo && duo.icons[key]) { symbols[name]=duo.icons[key]; continue; }
    const file=designImages.get(name);
    if (file) {
      // Keep arbitrary SVG markup outside the browsing document. An image
      // mask inherits currentColor without evaluating scripts or URL tags.
      const root=realpathSync(dirname(path));
      const source=resolve(root,file);
      if (realpathSync(source)!==source) throw Error('Invalid icon path: '+file);
      symbols[name]={mask:'data:image/svg+xml;base64,'+readFileSync(source).toString('base64')};
      continue;
    }
    const spelling=key.replace(/^sf\//,'').replace(/[._]/g,'-');
    const role=symbolAliases.find(([alias])=>alias===spelling)?.[1];
    const art=table.find(([portable,sf])=>key===portable || key==='sf/'+sf || portable===role) || table.find(([,sf])=>sf===key);
    if (!art) throw Error('Unsupported icon: ' + name);
    symbols[name] = art[2];
  }
}
const persist = !!ex.ex_persist_count;
const settings = settingsPlan(app, Array.from({length: persist ? ex.ex_persist_count() : 0}, (_, i) =>
  read(ex.ex_persist_key(i)).split(':').at(-1)));
const localized = !!ex.ex_language;
const permission = Array.from({length:ex.ex_service_count()},(_,i)=>i)
  .filter(i=>read(ex.ex_service_name(i))==='geolocationPermission');
const selects=indices.filter(i=>tag(i)==='select');
const lineMenus=selects.filter(i=>Array.from({length:ex.ex_style_count(i)},
  (_,j)=>read(ex.ex_style_key(i,j))).includes('option-lines'));
// Match web/src/option_lines.rs. In browsers without customizable
// selects the native picker still sees both lines as one option text.
if (lineMenus.length) css+='@supports (appearance:base-select){'
  +':where(select:has(>button)){background:Field;font:-webkit-small-control}'
  +':where(select:has(>button):enabled){color:FieldText}'
  +'select:has(>button),select:has(>button)::picker(select){appearance:base-select}'
  +'select:has(>button)::picker(select){max-width:min(24em,100vw);background:Canvas;color:CanvasText}'
  +'select:has(>button) option:not([hidden]){display:grid;grid-template-columns:auto 1fr;column-gap:.5em;align-content:center;padding-block:.35em}'
  +'select:has(>button) option small{grid-column:2;white-space:normal;font-size:.85em;color:color-mix(in srgb,currentColor 65%,transparent)}'
  +'selectedcontent small{display:none}}';
const fieldset=indices.some(i=>tag(i)==='fieldset');
const keyboardScript=widgetKeys(indices,i=>read(ex.ex_role(i)),i=>describe(ex,read,i,roles),schema,fieldset,i=>ex.ex_parent(i));
const linkAtoms=gestureStyles.has('atoms');
if (linkAtoms) {
  css+='[data-exact-atom]{border-radius:1em;padding-inline:.35em;background:color-mix(in srgb,currentColor 14%,transparent);-webkit-box-decoration-break:clone;box-decoration-break:clone}'
    +'[data-exact-atom-press]{cursor:pointer}';
}
if (gestureStyles.has('markup')) {
  css+='@layer{[data-exact-layout=m]>li::marker{font-variant-numeric:inherit;color:color-mix(in srgb,currentColor 62%,transparent)}'
    +'[data-exact-layout=i]{text-indent:-40px}[data-exact-layout=i]::marker{content:none}'
    +'[data-exact-layout=i]>span:first-child{display:inline-block;text-align:end;width:40px;white-space:pre;text-indent:0;opacity:.62}'
    +'[data-exact-layout=i]>span>[role=none]{display:inline list-item;counter-increment:list-item 0;list-style-position:inside}'
    +'[data-exact-layout=i]>span>[role=none]::marker{font-variant-numeric:inherit}}';
}
const bundledVideo=!player && indices.some(i=>tag(i)==='video');
const dynamic = bundledVideo || linkAtoms || !!ex.ex_wall || !!keyboardScript || haptics || lineMenus.length>0 || !!ex.ex_wants_viewport() || !!ex.ex_page_online || !!ex.ex_page_focus || permission.length>0 || flags.includes('#define EX_WEB_SCROLL 1') || localized || persist || routed || sources || dialogs || photos || meter || timers || lists || gestures || stock ||
  // A controlled select can be the only interactive element. Without
  // syncChoice a browser selects the first item even for an unmatched ID.
  itemEntry || selects.some(i=>ex.ex_has_text(i)) || flags.includes('#define EX_SELECT_ACTION 1') ||
  indices.some(i => ex.ex_kind(i) >= 4 || ex.ex_pressable(i) || ex.ex_event_mask(i));
if (!sdui && indices.some(i => ex.ex_heading(i))) css += '[data-exact-layout=h]{margin-block:0}';
const split=Number(flags.match(/#define EX_ROUTE_SPLIT (\d+)/)?.[1] || 0);
const splitPanes=JSON.parse(flags.match(/^#define EX_SPLIT_PANES (.+)$/m)?.[1] || 'null');
if (splitPanes) {
  const id=app.app?.id || app.id;
  let signature=flags.match(/#define EX_PANE_SIGNATURE "([a-f0-9]+)"/)[1];
  if (id) {
    let hash=0xcbf29ce484222325n;
    for (const byte of new TextEncoder().encode(id)) hash=BigInt.asUintN(64,(hash^BigInt(byte))*0x100000001b3n);
    signature=hash.toString(16).padStart(16,'0');
  }
  for (const pane of splitPanes) if (pane.min) pane.key='exact:pane:'+signature+':'+pane.name;
  css+='[data-route-column]{position:absolute!important;box-sizing:border-box!important;'
    +'inset-block:0!important;inset-inline:var(--route-left) 0!important;'
    +'min-inline-size:0!important;max-inline-size:none!important;inline-size:var(--route-width,auto)!important}'
    +'[data-route-hidden]{visibility:hidden!important}[data-route-split-empty]>button{display:block}'
    +'[data-route-grip]{position:absolute;inset-block:0;inline-size:8px;cursor:col-resize;touch-action:none;user-select:none;z-index:2}'
    +'[data-route-grip]:focus-visible{outline:2px solid currentColor;outline-offset:-2px}';
} else if (split) {
  const width=Number(flags.match(/#define EX_SPLIT_WIDTH (\d+)/)[1]);
  css+='[data-route-list][data-route-top=false]{visibility:hidden}'
    +'@media(min-width:900px){[data-route-list][data-route-top=false],'
    +'[data-route-list][data-route-top=false]~[data-route-top=true]{position:absolute!important;box-sizing:border-box!important;min-inline-size:0!important;max-inline-size:none!important}'
    +'[data-route-list][data-route-top=false]{visibility:visible;inset-inline-start:0!important;inset-inline-end:auto!important;inline-size:'+width+'px!important}'
    +'[data-route-list][data-route-top=false]~[data-route-top=true]{inset-inline-start:'+width+'px!important;inset-inline-end:0!important;inline-size:auto!important}}';
}
const stacked = routed && indices.some(i=>read(ex.ex_nav_back(i)) && !read(ex.ex_nav_key(i)));
if (stacked) css += '[data-route-frame]{pointer-events:none}[data-route-frame]>*{pointer-events:auto}';
if (indices.some(i=>tag(i)==='hr')) css+='@layer{[data-exact-layout=r]{width:100%}}html{color-scheme:light dark}';
if (indices.some(i=>tag(i)==='dl')) css+='@layer{[data-exact-layout=d]{margin-block:1em}}';
if (defaultLinks) css += (sdui?'a[href]':'a')+'{color:var(--exact-linktext,var(--exact-accent,light-dark(#0b66d6ff,#68a5feff)))}';
if (fieldset) {
  css+='fieldset,legend{border:0;margin:0;padding:0;min-inline-size:0}';
  css+=':is(fieldset,legend)>button:not([data-exact-layout=b]){display:flex;justify-content:center;box-sizing:border-box;appearance:auto}';
}
if (indices.some(i=>tag(i)==='header')) css+='header>button:not([data-exact-layout=b]){display:flex}';
if (indices.some(i => ex.ex_kind(i) === 3))
  css += '@layer{[data-exact-layout=b]{box-sizing:content-box}button[data-exact-layout=b]:disabled{opacity:.45}}';
if (indices.some(i => ex.ex_kind(i) === 4))
  css += 'input::placeholder{color:var(--exact-placeholder,revert)}';
if (dialogs) css += readFileSync('../web/src/alert.css', 'utf8').replace(/\/\*[\s\S]*?\*\//g, '').trim();
if (dialogs) css += 'button[data-destructive=true]:enabled{color-scheme:light dark;color:light-dark(#c90f1a,#fe7367)!important}';
if (grouped) css += `
[data-exact-list-style="inset-grouped"] {
  position:relative;background:Canvas;
  &>section,& [data-section-pos]>section{width:100%;max-width:720px;margin:0 auto 16px}
  &>section:not(:has(>header)){margin-top:16px}
  &>section~section:not(:has(>header)),& [data-section-pos="1"]>section:not(:has(>header)){margin-top:24px}
  & [data-section-pos]:not([data-section-end])>section:has(>footer){margin-bottom:24px}
  & section>header{padding:10px 16px;box-sizing:border-box;font-size:1rem;font-weight:600;color:light-dark(black,white)}
  & section>footer:not(:empty){padding:8px 16px 6px;font-size:.75rem;color:color-mix(in srgb,CanvasText 72%,Canvas)}
  & [role=list]{display:flex;flex-direction:column;margin:0 16px;overflow:hidden;border-radius:12px;
    background:Canvas;border:1px solid light-dark(color-mix(in srgb,CanvasText 12.157%,transparent),color-mix(in srgb,CanvasText 16.078%,transparent))}
  @supports(corner-shape:superellipse(2)){& [role=list]{border-radius:calc(12px * 1.52);corner-shape:superellipse(1.6)}}
  & [role=listitem]{display:contents}
  & [role=listitem]>:not(details){display:flex;flex-direction:row;align-items:center;gap:8px}
  & [role=listitem]>:not(details),& [role=listitem]>details>summary{box-sizing:border-box;
    min-height:52px;padding:15px 16px;font:inherit;text-align:start;overflow-wrap:break-word;hyphens:auto}
  & [role=listitem]>details[open]::details-content{display:flex;flex-direction:column;padding:0 16px 15px;box-sizing:border-box}
  & [role=listitem]:not(:last-child)>details{background:linear-gradient(color-mix(in srgb,CanvasText 12.157%,transparent) 0 0) 16px bottom/100% 1px no-repeat}
  & [role=listitem]:not(:last-child)>:not(details){
    background:linear-gradient(light-dark(color-mix(in srgb,CanvasText 12.157%,transparent),color-mix(in srgb,CanvasText 16.078%,transparent)) 0 0)
      content-box 0 calc(100% + 15px)/calc(100% + 100vw) 1px no-repeat padding-box}
  & [role=listitem]>:is(label,a)>:first-child{min-width:0;flex-grow:1}
  & [role=listitem]>label{flex-wrap:wrap}
  & [role=listitem]>label>select{min-width:0;max-width:100%}
  & [role=listitem]>a{color:CanvasText}
  & [role=listitem] dl{margin-block:0;display:flex;align-items:center;flex-wrap:wrap;gap:0 .5rem}
  & [role=listitem] dt{min-width:0;max-width:100%;flex:1 0 auto}
  & [role=listitem] dd{min-width:0;margin-inline-start:0;color:color-mix(in srgb,CanvasText 72%,Canvas)}
  & [role=listitem]>button{width:100%;background:none;border:none;appearance:none;color:AccentColor}
  & [role=listitem]>button:disabled{color:GrayText}
  & [role=listitem]>button[data-destructive]:enabled{color:light-dark(#ff383c,#ff4245)}
  & [role=listitem] svg{width:1.415rem;height:1.17625rem;margin-right:.5225rem;flex-shrink:0;color:AccentColor}
  & [role=listitem] svg[data-accessory]{width:.82em;height:.82em;margin:0;color:GrayText}
}`.replace(/\s+/g,' ');
const offsets=offsetSource(compiled);
let resize=offsets ? '\n'+offsets+'\n' : '';
let hintScript='';
if (flags.includes('#define EX_HINTS 1')) {
  const opts=app.web_tooltips??{};
  const features=['interest'];
  for (const [key,name] of Object.entries({show_shortcuts:'chord',ignore_drags:'drag',
    dismiss_on_background_move:'background',dismiss_on_keydown:'keydown',follow_on_resize:'follow'}))
    if (opts[key]===true) features.push(name);
  if (opts.placement==='below') features.push('below');
  if (opts.pointer_center_max_width>0) features.push('center');
  let source=template('tooltip',features).replace('document.currentScript.parentElement','document.body')
    .replace('/*apple*/false',"/Mac|iPhone|iPad/.test(navigator.platform)");
  for (const [name,marker] of Object.entries({focus_delay_ms:'/*focus*/180',hover_delay_ms:'/*hover*/380',
    pointer_center_max_width:'/*centerWidth*/0',viewport_inset:'/*inset*/0'})) {
    const value=opts[name];
    if (value===undefined) continue;
    if (!Number.isInteger(value) || value<0 || value>65535) throw Error('Invalid web_tooltips.'+name);
    source=source.replace(marker,String(value));
  }
  hintScript='\n'+source+'\n';
  if (dynamic) resize+=hintScript;
  const tip=':is([role=tooltip][popover=manual],[data-exact-hint])';
  css+=tip+':popover-open{position:fixed;inset:auto;margin:0;pointer-events:none;max-height:100vh;box-sizing:border-box}'+
    ':where('+tip+':popover-open){width:max-content;max-width:100vw;white-space:normal;overflow-wrap:anywhere}';
  if (opts.show_shortcuts) css+='[data-tooltip-shortcut]::after{content:attr(data-tooltip-shortcut);margin-inline-start:.5em;white-space:nowrap}';
}
if (bundledVideo) {
  // Select the upstream frame controller for a single source. Commands
  // arrive with their target resolved by the app's ordinary id lookup.
  resize+='\nfunction focusById(el,key,run){run(el)}\n'+
    template('media',['media.part','media.seek','media.early','media.times'])+
    '\naddEventListener("pagehide",e=>{if(!e.persisted)mediaDestroyAll()});\n';
}
if (ex.ex_wall) {
  resize+='\nfunction watchWallTime(platformSample){\n'
    +'const platformChanged=platformSample,r=document.body,hidden=false;\n'
    +readFileSync('../web/src/wall-events.js','utf8')
    +"\naddEventListener('languagechange',platformChanged);"
    +"return ()=>{stop();removeEventListener('languagechange',platformChanged)};}\n";
}
if (sheets) {
  for (const file of ['route-sheet','route-dialog']) {
    css += readFileSync('../web/src/'+file+'.css', 'utf8')
      .replace(/\/\*\}else\{\*\/[\s\S]*?\/\*\}(dialog|resize)\*\//g, '')
      .replace(/\/\*[\s\S]*?\*\//g,'').replace(/\s*\n\s*/g,'');
  }
  const source = readFileSync('../web/src/route-sheet.js','utf8');
  const sheetResize = source.match(/function routeResize\([\s\S]*?\n\}/)?.[0];
  if (!sheetResize) throw Error('Missing routeResize in web/src/route-sheet.js');
  resize+=sheetResize;
}
let shortcuts='';
if (app.web_shortcuts!==undefined) {
  const settings=app.web_shortcuts;
  const fields=['in_editors','repeat','when_hidden'];
  if (!settings || typeof settings!=='object' || Array.isArray(settings) ||
      Object.entries(settings).some(([key,value])=>!fields.includes(key) ||
        !Array.isArray(value) || value.some(chord=>typeof chord!=='string')))
    throw Error('Invalid web_shortcuts policy');
  const source=readFileSync('../web/src/shortcuts.js','utf8').split('/*pads{*/')[0]
    .replace('document.currentScript.parentElement','document.body')
    .replace(/\/\*[^*]*\*\//g,'');
  const policy=JSON.stringify({in_editors:[],repeat:[],...settings}).replaceAll('<','\\u003c');
  if (indices.some(i=>Array.from({length:ex.ex_style_count(i)},
      (_,j)=>read(ex.ex_style_key(i,j))).includes('aria-keyshortcuts')))
    shortcuts='\n{const policy='+policy+';\n'+source+'\n}\n';
}
const snapEvents=indices.some(i=>ex.ex_event_mask(i)&(1<<29));
if (snapEvents) {
  // Snap targets in this host use the compiler's row key. Preserve the
  // upstream native and scrollend paths for choosing both target elements.
  const source=readFileSync('../web/src/snap-change.js','utf8');
  const start=source.indexOf('function snapTargets(');
  if (start<0) throw Error('Missing snapTargets in web/src/snap-change.js');
  resize+='\nconst snapKeys=new WeakMap();\n'+
    'function snapTarget(el){return el?[el.id,snapKeys.get(el)?.()??null]:null}\n'+source.slice(start);
}
const pointerEvents=flags.includes('#define EX_POINTER_EVENTS 1');
const resizeEvents=!!ex.ex_resize;
const intersections=!!ex.ex_control_mask && indices.some(i=>ex.ex_control_mask(i)&64);
const listScroll=!!ex.ex_control_mask && indices.some(i=>ex.ex_control_mask(i)&128);
const listStart=indices.some(i=>ex.ex_event_mask(i)&512);
const heightHandles=gestureStyles.has('heightDragFor');
if (pointerEvents || resizeEvents || layoutPans || heightHandles || intersections) resize+='\nconst r=document.body;\n';
if (intersections) resize+='\nconst windowLists=new WeakMap();\n'+readFileSync('../web/src/intersect.js','utf8');
if (resizeEvents) resize+=readFileSync('../web/src/resize.js','utf8');
if (pointerEvents) {
  const payload=readFileSync('../web/src/pointer-payload.js','utf8')
    .replace('/*pointer.owner*/','pointerOwner??')
    .replace(/\/\*character\{\*\/.*?\/\*\}character\*\//g,'');
  // The original press tracker listens for the root's retirement.
  resize+=readFileSync('../web/src/pointer.js','utf8')+'\n'+payload;
}
if (linkAtoms && flags.includes('#define EX_ATOM_EVENTS 1')) resize+='\n'+template('atom-press',[]);
const wheelEvents=flags.includes('#define EX_WHEEL_EVENTS 1');
if (wheelEvents) resize += '\n'+readFileSync('../web/src/wheel.js','utf8');
if (gestures) resize += '\n' + readFileSync('../web/src/drag-velocity.js','utf8');
if (layoutPans) resize+='\n'+template('layout-pan',[]);
if (haptics) resize+='\n;('+readFileSync('../web/src/press-haptic.js','utf8')+')(document.body);\n';
if (heightHandles) {
  resize+='\n'+readFileSync('../web/src/height-drag.js','utf8');
  css+=':where([data-exact-height-target]){box-sizing:border-box}:where([data-exact-height-handle]){touch-action:pan-x pinch-zoom}[data-exact-hold-height]{transition:height 0s!important}';
}
if (photoHandles || taps) {
  const runtime=readFileSync('../web/src/motion-runtime.js','utf8');
  function geometry(from,to) {
    const start=runtime.indexOf('function '+from+'('), end=runtime.indexOf(to,start);
    if (start<0 || end<=start) throw Error('Missing upstream '+from);
    resize+='\n'+runtime.slice(start,end);
  }
  if (photoHandles) geometry('observePhotoGeometry','function bindPhotoHandle(');
  if (taps) geometry('tapPosition','/*}else{*//*}tap*/');
}
const segments=flags.includes('#define EX_VIEWPORT_SEGMENTS 1');
const posture=flags.includes('#define EX_VIEWPORT_POSTURE 1');
const density=flags.includes('#define EX_WATCH_DENSITY 1');
if (density) resize += '\n'+readFileSync('../web/src/viewport-resolution.js','utf8');
if (posture) resize += '\n'+readFileSync('../web/src/viewport-posture.js','utf8');
if (duo || segments) {
  resize += '\n'+readFileSync('../web/src/viewport-segments.js','utf8');
}
// A plain link can use light-dark() for its ink without opting the
// document into dark controls. Modal sheets and grouped rows opt in.
// Literal branches may change later. A bound shadow can also supply
// a light-dark() pair directly on the first frame.
const pairedShadow=flags.includes('#define EX_PAIRED_SHADOW 1') || gestureStyles.has('box-shadow') &&
  indices.some(i=>{
    for (let j=0;j<ex.ex_style_count(i);++j)
      if (read(ex.ex_style_key(i,j))==='box-shadow' && read(ex.ex_style_value(i,j)).includes('light-dark(')) return true;
    return false;
  });
if (chat || history || player || grouped || sheets || pairedShadow ||
    usesRolePair(ex,read,indices,roles) || indices.some(i => tag(i) === 'svg' || read(ex.ex_color(i)).includes('light-dark(')))
  css += 'html{color-scheme:light dark}';
if (ex.ex_full_height(0)) css += 'html{height:100%;height:100dvh}body{height:100%}';
const root=describe(ex,read,0,roles);
const paint=ground(root);
const liveGround=dynamic && flags.includes('#define EX_LIVE_GROUND 1');
const panelRoot=flags.includes('#define EX_PANEL_GROUND 1');
if (!panelRoot && (paint || liveGround)) {
  // The page has its initial paint before activation. Binding changes
  // update private variables so a later stylesheet can still win.
  const raw=root.style['color-scheme'];
  const scheme=['light','dark','light dark','dark light'].includes(raw) ? raw : '';
  const prefix=liveGround && raw!==undefined
    ? '--exact-scheme:'+(scheme||'unset')+';color-scheme:var(--exact-scheme);'
    : scheme ? 'color-scheme:'+scheme+';' : '';
  const fill=liveGround
    ? '--exact-ground:'+(paint||'unset')+';background-color:var(--exact-ground)'
    : 'background-color:'+paint;
  css+='body{'+prefix+fill+'}';
}
css += 'body{margin:0;font:1rem system-ui,sans-serif}';
if (indices.some(i=>tag(i)==='textarea')) css+='@layer{textarea{font-family:inherit;white-space:pre-wrap;overflow-wrap:break-word}}';
if (sdui) css += sdui.demoCss;
if (indices.some(i=>Array.from({length:ex.ex_style_count(i)},(_,j)=>read(ex.ex_style_key(i,j))).includes('popover')))
  css+='[popover]:not(:popover-open){display:none!important}';
if (files) css += '[popover=auto]{box-sizing:border-box;padding:5px;border-radius:6px;border:1px solid GrayText;}'
  +'[popover=auto]>button{text-align:start;padding:6px}'
  +'[data-testid=drag-text]{display:flex;text-decoration:none}';
if (sheet) css += 'textarea{resize:none;box-sizing:border-box}body{min-width:636px}';
if (shop) css += 'html{color-scheme:light}body{background:#fff}a[aria-disabled=true]{display:flex;text-decoration:underline #0b66d6}';
if (train) css += train.theme+readFileSync('web/train.css','utf8');
if (duo) css += duo.css;
if (book) {
  const {minWidth,minHeight}=app.host.linux.window;
  css += 'body{min-width:'+minWidth+'px;min-height:'+minHeight+'px}textarea{font:inherit;box-sizing:border-box;resize:none}'
    +'[data-testid=markdown-preview]{white-space:pre-wrap;overflow:auto;overflow-wrap:anywhere;padding:2px;box-sizing:border-box}'
    +'[data-testid=sidebar],[data-testid=note-list-pane]{position:relative}'
    +'[data-testid=notes-scroll]>[role=list]{height:100%;box-sizing:border-box}'
    +'[data-testid=editor-pane]>div{min-height:0}'
    +'[data-testid=editor-pane] input,[data-testid=notes-scroll] button{box-sizing:border-box}'
    +'[data-testid=search-input]{min-width:0}'
    +'[data-testid=sidebar] input[type=range]{position:absolute;clip-path:inset(50%);margin:0}'
    +'[data-testid=sidebar]:has([data-testid=sidebar-size]:focus-visible),[data-testid=sidebar]:has([data-testid=list-size]:focus-visible)+div{outline:2px solid Highlight;outline-offset:-2px}'
    +'[role=radio]{border-radius:6px;font-size:13px!important}'
    +'[role=radio][aria-checked=true]{background-color:color-mix(in srgb,CanvasText 10%,transparent)!important}';
}
const movement=motionPlan(ex,read,indices);
css+=movement.css;
// Keep the published default snapshot visible until activation, unless
// the browser already knows it disagrees with that contrast preference.
function guardContrast() {
  const media=['custom','less','more'].map(v=>matchMedia('(prefers-contrast: '+v+')'));
  const pending=document.createElement('style');
  pending.dataset.exactViewportPending='';
  pending.textContent='[data-exact-initial]{visibility:hidden}';
  const sample=()=>{
    if (media.some(q=>q.matches)) document.head.append(pending);
    else pending.remove();
  };
  for (const q of media) q.addEventListener('change',sample);
  sample();
  document.body.addEventListener('exact-viewport-ready',()=>{
    for (const q of media) q.removeEventListener('change',sample);
    pending.remove();
  },{once:true});
}
let markup = '', policy='';
const snapshots=app.web?.snapshots!==undefined;
const early=alternates && !!ex.ex_live_page && !snapshots && !sources && !persist && !timers &&
  !indices.some(i=>ex.ex_kind(i)>=4 || ex.ex_event_mask(i) || read(ex.ex_icon(i)) && tag(i)!=='image');
if (ex.ex_build_page || snapshots) {
  const { publish } = await import('./static-pages.mjs');
  if ((sources && !snapshots) || timers || persist || localized || permission.length)
    throw Error('A static page cannot depend on a live service');
  const local=snapshots && (await import('./snapshots.mjs')).localSnapshots(ex,read,dirname(path),app.web,
    Number(flags.match(/^#define EX_PROJECTED_RESPONSE (\d+)$/m)?.[1] || 65535));
  process.stdout.write(publish(ex, indices, escape, app.lang || 'en', title, undefined, local));
} else if (dynamic) {
  if (!duo && indices.some(i=>Array.from({length:ex.ex_style_count(i)},
      (_,j)=>read(ex.ex_style_key(i,j))).includes('retainFocus')))
    resize+='\n;((r)=>{'+readFileSync('../web/src/control/retain-focus.js','utf8')+'})(document.body);\n';
  const opening=sources && !localReads && !streams && flags.includes('#define EX_CLIENT_ROUTES 1') && wasm.length<8*1024*1024 &&
    !ex.ex_wants_viewport() && !ex.ex_live_page && !ex.ex_wall && !offsets && !persist && !localized &&
    !history && !chat && !identity && !player && !sdui && !book && !files && !sheet && !shop && !train && !duo;
  const defs = {
    OPENING: opening,
    LIVE_READS: !!ex.ex_live_state, SOURCE_LIMITS: !!ex.ex_request_timeout,
    EVENT_STREAMS: streams, STREAM_MARKDOWN: !!streams && app.web_live_markdown===true,
    LOCAL_READS: localReads && localReads.map(([, ,params])=>params),
    OPTION_ROWS: indices.some(i=>tag(i)==='option' || tag(i)==='optgroup'),
    SELECTS: selects.length>0, LINE_MENUS: lineMenus.length ? lineMenus : null,
    LAYOUT_PANS: layoutPans, PHOTO_HANDLES: photoHandles, HEIGHT_HANDLES: heightHandles,
    READ_BOXES: !!ex.ex_read_boxes, RESIZE_EVENTS: resizeEvents,
    COLOR_ROLES: roles, LIVE_GROUND: liveGround && !panelRoot, ROOT_SNAPSHOT: liveGround, MARKUP: gestureStyles.has('markup'), CONTRAST: !!ex.ex_viewport_contrast,
    BOUND_DIALOGS: !!ex.ex_dialog_bound,
    EXIT_ROWS: movement.exit,
    TRANSITION_ROWS: movement.transitions,
    PAGE_ONLINE: !!ex.ex_page_online,
    PAGE_FOCUS: !!ex.ex_page_focus,
    UTC_OFFSETS: !!offsets, WALL_TIME: !!ex.ex_wall, COLOR_SCHEME: !!ex.ex_viewport_dark,
    WATCH_VIEWPORT: !!ex.ex_wants_viewport() && !train && !duo && !files && !sheet,
    WATCH_SEGMENTS: segments, WATCH_POSTURE: posture, WATCH_DENSITY: density,
    PERMISSION_SITES: permission.length ? permission : null,
    LOCALIZED: localized,
    FIELD_EVENTS: indices.some(i=>ex.ex_event_mask(i)&(255<<19)),
    SNAP_EVENTS: snapEvents, POINTER_EVENTS: pointerEvents,
    INTERSECTIONS: intersections, LIST_SCROLL: listScroll, LIST_START: listStart,
    LINK_ATOMS: linkAtoms, CONTROL_EVENTS: !!ex.ex_control_mask,
    ANCHORS: indices.some(i=>Array.from({length:ex.ex_style_count(i)},(_,j)=>read(ex.ex_style_key(i,j))).includes('position-anchor')),
    WHEEL_EVENTS: wheelEvents,
    WINDOW_UNLOAD: flags.includes('#define EX_WINDOW_UNLOAD 1'),
    FOCUS_EVENTS: flags.includes('#define EX_FOCUS_EVENTS 1'),
    STOP_EVENTS: flags.includes('#define EX_STOP_EVENTS 1'),
    GUARD_PANES: JSON.parse(flags.match(/^#define EX_GUARD_PANES (.+)$/m)?.[1] || 'null'),
    ROUTE_RESET: !!ex.ex_reset_id,
    SESSION_KEY: sessionKey(),
    SESSION_READS: !!ex.ex_session_check,
    ROUTE_SPLIT: split, SPLIT_WIDTH: Number(flags.match(/#define EX_SPLIT_WIDTH (\d+)/)?.[1] || 0), SPLIT_PANES: splitPanes, SAVED_ROUTES: !!ex.ex_history_id,
    QUERY_ROUTES: flags.includes('#define EX_QUERY_ROUTES 1'),
    ROUTE_FRAGMENT: flags.includes('#define EX_ROUTE_FRAGMENT 1'),
    WEB_SCROLL: flags.includes('#define EX_WEB_SCROLL 1'),
    RESPONSE_LIMIT: Number(flags.match(/^#define EX_PROJECTED_RESPONSE (\d+)$/m)?.[1] || 65535),
    CONTROL_COMMANDS: flags.includes('#define EX_CONTROL_COMMANDS 1'),
    WINDOW_COMMANDS: flags.includes('#define EX_WINDOW_COMMANDS 1'),
    WINDOW_LINKS: flags.includes('#define EX_WINDOW_LINKS 1'),
    WINDOW_FOCUS: flags.includes('#define EX_FOCUS 1'),
    FOCUS_TARGET: flags.includes('#define EX_TARGETS 1'),
    PERSIST_SETTINGS: settings, PERSIST_NAMED: !!settings,
    PERSIST_IMPORTS: !!settings && settings.some(slot => slot?.sources),
    PERSIST_WINDOWS: !!settings && settings.some(slot => slot?.tab),
    PERSIST_ORIGIN: !settings || settings.some(slot => !slot?.tab),
    PERSIST: persist, SOURCE: sources, VISIT_READS: !!ex.ex_request_visit, ROUTED: routed, STACK_FRAMES: stacked, SHEETS: sheets, DIALOGS: dialogs, PHOTOS: photos, ALTERNATE_IMAGES: alternates, EARLY_IMAGES: early, IDENTITY: identity, NOTES: notes,
    METER: meter, TIMERS: timers, LISTS: lists, PROJECTED: flags.includes('#define EX_PROJECTED_') &&
      Array.from(flags.matchAll(/^#define EX_PROJECTED_(\d+) 1$/gm), match=>Number(match[1])), GROUPED: grouped, GESTURES: gestures, TAPS: taps,
    FRAME_TASKS: frameTasks, READ_CLOCK: flags.includes('#define EX_PERFORMANCE_NOW 1'),
    STOCK: stock, BADGE: badge, FRAME: frame, CAPTURE: capture, SENTRY: sentry,
    STOCK_LABELS: labels, STOCK_CAMERA: camera, STOCK_PASTEBOARD: pasteboard,
    STOCK_KEY: (app.app?.id || app.id || 'exact:stock') + '.v1',
    PANES: panes, VIEWER: viewer, TERMINAL: terminal, METADATA: metadata,
    HEAD_DEFAULT: title, LIVE_PAGES: !!ex.ex_live_page, LOCAL_CHAT: chat, CHAT_HISTORY: history, PLAYER: player, BUNDLED_VIDEO: bundledVideo,
    SDUI:!!sdui, SDUI_SERVER:connected, FIELDBOOK:book, FILES:files, PENDULUM_HASH:artifact || '', SYMBOLS: symbols, DATA: opening ? null : wasm.toString('base64'),
    SHEET:sheet, SHEET_STOCK:sheet ? readFileSync('../apps/sheet/Stock.tsv','utf8') : '',
    SHOP:shop, ITEM_ENTRY:itemEntry, CALTRAIN:!!train, DECK_HTML:deck ? deck.html : '', DECK_READY:deck ? deck.message : '',
    DUO:!!duo, GUIDE_LIST:guideList, DUO_THEME:duo ? duo.theme : {},
  };
  const bundle = await Bun.build({
    entrypoints: ['web/host.js'], minify: true, target: 'browser', format: 'esm',
    plugins:[sdui?.demoPlugin,localReads && readPlugin(dirname(path),localReads),
      identity && viewPlugin(dirname(path),'diagnostics'),
      labels && viewPlugin(dirname(path),'labels'),
      camera && viewPlugin(dirname(path),'camera'),
      pasteboard && viewPlugin(dirname(path),'pasteboard'),
      guideList && viewPlugin(dirname(path),'guide-list'),
      itemEntry && viewPlugin(dirname(path),'item-entry')].filter(Boolean),
    define: Object.fromEntries(Object.entries(defs).map(([key,value]) => [key, JSON.stringify(value)])),
  });
  if (!bundle.success) throw new AggregateError(bundle.logs);
  const script = shortcuts + resize + (movement.before + (await bundle.outputs[0].text()) + movement.after + keyboardScript).replace(/<\/script/gi,'<\\/script');
  if (history || player || sdui || book || files || sheet || shop || train || duo) {
    // Private, selected documents and media use no network resources.
    const hash = createHash('sha256').update(script).digest('base64');
    const frameHash=artifact || deck?.hash || duo?.hash;
    const frame=frameHash ? `'sha256-${frameHash}'` : '';
    const resources=connected ? "connect-src 'self'; frame-src 'none'; " :
      sdui || train || duo ? "frame-src 'self'; " : player ? 'media-src blob:; ' : '';
    policy = `<meta http-equiv="Content-Security-Policy" content="default-src 'none'; script-src 'sha256-${hash}' 'wasm-unsafe-eval' ${frame}; style-src 'unsafe-inline'; img-src data:${files||train||duo?' blob:':''}; ${resources}base-uri 'none'; form-action 'none'">`;
  }
  // A streamed reply may follow the session. Do not wait for the
  // parser to finish before activating the first controls.
  if (opening || bundledVideo) markup=(opening ? (await import('./opening.mjs')).openingScript(wasm,binding) : '')+
    '<script>(async()=>{'+script+'})()</script>';
  else markup = '<script type="module">' + script + '</script>';
}
const initialPage=(bundledVideo || ex.ex_viewport_contrast || (liveGround && paint && !sources && !ex.ex_live_page)) && !policy;
function initialMarkup() {
  const parts = [];
  for (const i of indices) {
    if (!ex.ex_visible(i) || tag(i)==='head') continue;
    const parent = ex.ex_parent(i);
    const node = describe(ex, read, i, roles);
    const part = node.markup==='markdown' ? {...node,text:'',children:markdownNodes(node.text)} : { ...node, children: [] };
    if (early && ex.ex_pressable(i) && node.name!=='a') part.attrs['data-exact-control']=i;
    if ((early || !dynamic) && tag(i)==='image') initialImage(part,read(ex.ex_icon(i))||read(ex.ex_text(i)),symbols);
    if (bundledVideo && tag(i)==='video' && ex.ex_asset_size(i)) {
      const data=Buffer.from(ex.memory.buffer,ex.ex_asset_data(i),ex.ex_asset_size(i));
      part.attrs.src='data:video/mp4;base64,'+data.toString('base64');
      part.attrs['data-exact-video']=i;
      if (part.attrs['data-muted']==='true') part.attrs.muted='';
    }
    if (parent >= 0) parts[parent].children.push(part);
    parts[i] = part;
  }
  function render({ name, attrs, style, text, children }) {
    const css = Object.entries(style).map(([k,v]) => k + ':' + v).join(';');
    if (css) attrs.style = css;
    const attributes = Object.entries(attrs).map(([k,v]) => ' '+k+'="'+escape(v)+'"').join('');
    const open = '<' + name + attributes + '>';
    if (name === 'input' || name === 'img' || name === 'hr' || name === 'br') return open;
    return open + escape(text) + children.map(render).join('') + '</' + name + '>';
  }
  if (dynamic) {
    const guard=ex.ex_viewport_contrast ? '<script>('+guardContrast+')()</script>' : '';
    const hold=early ? '<script>('+holdPresses+')(document.currentScript.previousElementSibling)</script>' : '';
    return guard+'<div data-exact-initial style="display:contents">'+
      render(parts[0])+'</div>'+hold+markup;
  }
  const listeners=shortcuts+hintScript;
  return render(parts[0])+(listeners ? '<script type="module">'+listeners+'</script>' : '');
}
if (!early && !snapshots && !ex.ex_build_page && (!dynamic || initialPage)) markup=initialMarkup();
// Only recognized tokens belong in the viewport metadata.
const initialFit=(!routed && ['auto','cover','contain'].includes(root.viewport)) ? root.viewport :
  (meter || stock || badge || frame || shop || train ? 'cover' : '');
const keyboard=root.style['interactive-widget'];
const viewport=(initialFit ? ',viewport-fit='+initialFit : '') +
  (!routed && ['resizes-content','resizes-visual','overlays-content'].includes(keyboard) ? ',interactive-widget='+keyboard : '');
const language = localized ? read(ex.ex_language_tag()) : 'en';
if (!snapshots && !ex.ex_build_page) {
  const documentHtml=head=>'<!doctype html><html lang="' + escape(language) + '"><head><meta charset="utf-8">' + policy + '<title>' + escape(head.title)
    + '</title><meta name="viewport" content="width=device-width,initial-scale=1' + viewport
    + '"><link rel="icon" href="data:,"><style>'
    + css + '</style>' + metadataTags(head,escape) + '</head><body>' + (early ? initialMarkup() : markup) + '</body></html>';
  if (ex.ex_live_page) {
    const { publish } = await import('./static-pages.mjs');
    process.stdout.write(publish(ex,indices,escape,language,title,documentHtml));
  } else process.stdout.write(documentHtml(headReader(ex,read,title)()));
}

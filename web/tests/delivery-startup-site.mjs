import {expect} from 'bun:test';
import {readFileSync} from 'node:fs';
import {join} from 'node:path';
import {withoutStartupRefusal} from './support/reply-script.mjs';
import {inlineDevelopment, routeScripts} from './support/route-scripts.mjs';
import {once} from './support/differential.mjs';

function checkOrSeed(check, seed, failure) {
  if (!seed) return check();
  expect(check).toThrow(failure);
  console.log('COLD_SHELL_SEED ' + failure);
}
const pause = 'cold=startupBoundary();';
const current = "if(!startupAccepts(entry))return;";
const earlyTake = 'launch?.take(entry.resource,request,forced,routeTop()[2])';
const journalTurn = 'if(cacheUndo){queueMicrotask(()=>turn(body));return;}';
const badStatus = 'if(reply.status<200||reply.status>=300)';
const seeds = {
  statusOnly: html => once(once(html, 'function release(){', 'function release(){if(resources[0].failed)return;'),
    current, "if(entry.status!=='Pending')return;"),
  lateJournal: html => once(html, journalTurn, journalTurn.replace('queueMicrotask', 'setTimeout')),
  wrongEntry: html => once(once(html, 'if(held)entry.controller=held.controller;', ''), current,
    "if(held)return sendRequest(resources[entry.resource].active,referrer,held);" + current),
  inline: html => once(html, pause, ''),
  cancelled: html => once(html, current, ''),
  unclaimed: html => once(html, earlyTake, earlyTake.replace('request,forced,', 'request,true,')),
  swallowed: html => once(html, current, current + 'if(held)return;'),
  doubled: html => once(html, 'const result=turn(apply(decodeReply(entry,reply)));',
    'const result=turn(apply(decodeReply(entry,reply)));turn(apply(decodeReply(entry,reply)));'),
  perEntry: html => once(once(html, 'let timer=setTimeout(open);', 'let timer=activate?setTimeout(open):0;'),
    'cold.then(()=>{', 'new Promise(done=>setTimeout(done)).then(()=>{'),
  http: html => once(html, badStatus, 'if(reply.status<200||reply.status>=600)'),
  eagerStart: html => once(html, 'else r.exactLaunchScript?.exactLaunch?.onSettled?.(wake);', 'else wake();'),
  retireEarly: html => once(html, 'launchScript.remove();', 'launchScript.remove();launch.retire();'),
  // Both positional adoption and the first cold patch prepare their rows here.
  activationThrow: html => once(html, 'const view=()=>{',
    'const view=()=>{throw Error("view preparation failed");'),
  interceptEarly: html => once(html, 'if(adoption||publishing||!r.isConnected',
    'if(publishing||!r.isConnected'),
  staleEntry: html => {
    html = once(html, 'function activate(){try{', 'const oldAddress=routeAddress(),oldRecord=current();function activate(){try{');
    html = once(html, 'function routeOpen(){const start=current();', 'function routeOpen(){const start=oldRecord;');
    return once(html, 'const d=routeURL(routeAddress(),true)', 'const d=routeURL(oldAddress,true)');
  },
  resumeTwice: html => once(once(html, 'if(timer===null||!hidden', 'if(!hidden'),
    'clearTimeout(timer);timer=null;', 'clearTimeout(timer);'),
  scrollReset: html => once(html, 'if(startupScroll!==undefined&&(!current().scroll||startupScroll))return;', ''),
  skipSavedScroll: html => once(html,
    'if(startupScroll!==undefined&&(!current().scroll||startupScroll))return;',
    'if(startupScroll!==undefined)return;'),
  windowScroll: html => once(html, 'x!==scrollX||y!==scrollY||nodes.some', 'nodes.some'),
  nodeScroll: html => once(html, '||nodes.some(([n,left,top])=>n.scrollLeft!==left||n.scrollTop!==top)', ''),
  excessScroll: html => once(html, 'n.scrollLeft!==left||n.scrollTop!==top',
    '(n.scrollLeft,n.scrollLeft)!==left||n.scrollTop!==top'),
  strictAddress: html => once(html, 'const d=routeURL(routeAddress(),true)', 'const d=routeURL(routeAddress())'),
  dropFragment: html => once(html, 'published?url:url+location.hash', 'url'),
  lostControls: html => once(html, /controlActivate\(\);(.{0,60}?)if\(controlRestored\)controlSnapshot\(\);/,
    'if(!controlRestored)controlActivate();$1'),
  helperChild: html => once(html,
    'const children=parent===r?Array.from(parent.children).filter(n=>n.dataset.k!==undefined):parent.children;',
    'const children=parent.children;'),
  claimByInstance: html => once(html, 'currentEntry?.key===launchEntry?.key', 'currentEntry===launchEntry'),
  claimByAddress: html => once(html, 'currentEntry?.key===launchEntry?.key', 'currentEntry'),
  guardOnPublish: html => once(html, 'record=null;if(adoption)return;if(navigationType',
    'record=null;if(!published)return;if(navigationType'),
  earlyAddress: html => once(html, 'stamp=writeRecord=()=>{};', ''),
  competingAddress: html => once(html, 'stamp=writeRecord=()=>{};',
    'writeRecord=()=>{};stamp=url=>{if(url)location.replace(url);};'),
  recordWhileHeld: html => once(html, 'stamp=writeRecord=()=>{};', 'stamp=()=>{};'),
  lostDeadline: html => once(html, 'timer=setTimeout(open,250);', 'timer=setTimeout(()=>{},250);'),
  extraHoldTimer: html => once(html, 'timer=setTimeout(open,250);',
    'timer=setTimeout(open,250);setTimeout(open,250);'),
  silentFirst: withoutStartupRefusal,
  lateClock: html => once(once(html, 'else startClock();', ''),
    'function activate(){try{', 'function activate(){try{startClock();'),
  missingExit: html => once(html, "addEventListener('pagehide',pageExit);", ''),
};
function refuseFirst(html) {
  return once(html, /function turn\(body(?:,retry)?\)\{/,
    '$&const change=body;body=()=>{change();if(startup.refuse)throw Error("first turn refused");};');
}
// These change the launch script, which stays in the document.
const launchSeeds = ['missingExit', 'claimByInstance', 'claimByAddress'];
// The early press recorder also starts with a block. Only the loader declares its door d.
const activationTag = /<script>(?=\(|\{[^;]*,d=e=>|if\(!document\.currentScript)/;
function gapPublication(html) {
  // Let the browser parse and operate on the trunk document before its inline script runs.
  expect(html.split(activationTag)).toHaveLength(2);
  const at = html.search(activationTag);
  const end = html.indexOf('</script>', at);
  const script = JSON.stringify(html.slice(at + '<script>'.length, end)).replaceAll('<', '\\u003c');
  return html.slice(0, at) + '<script>beforeActivation();startup.resume=()=>{' +
    'const script=document.createElement("script");script.textContent=' + script +
    ';document.body.append(script);};document.currentScript.remove();' + html.slice(end);
}
function startupSite(dir, path, seed, countAdoption, {trunk, countHold} = {}) {
  const scripts = routeScripts();
  const read = file => inlineDevelopment(dir, readFileSync(join(dir, file), 'utf8'));
  const observe = html => once(html, activationTag, `<script>beforeActivation(${html.includes('<script defer src=')});`);
  let html = read(path.startsWith('/arrivals/') ? 'routes/1.html' : 'index.html');
  if (['refuseFirst', 'silentFirst'].includes(seed)) html = scripts.edit(dir, html, refuseFirst);
  if (countHold) {
    const first = "if(turn(()=>{})==='CommitRefused')throw turn.error;";
    html = once(html, first, first + 'writeRecord({holdWitness:true});');
  }
  if (trunk) html = gapPublication(html);
  else {
    const change = typeof seed === 'function' ? seed : seeds[seed];
    html = launchSeeds.includes(seed) ? change(html) : scripts.edit(dir, html, change);
    if (countAdoption) html = once(html, 'function activate(){try{',
      'function activate(){startup.adoption=(startup.adoption??0)+1;try{');
    html = observe(html);
  }
  return pathname => {
    if (pathname.startsWith('/regions/')) return scripts.region(dir, pathname);
    const body = pathname === '/other' ? observe(read('other/index.html')) : html;
    return new Response(body, {headers:{'content-type':'text/html'}});
  };
}

export {activationTag, checkOrSeed, startupSite};

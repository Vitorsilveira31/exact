// Embed the fixture's original markup and stylesheet in a sandbox with
// an opaque origin. Resolve its module's one JSON result during the build.
// The guest can test messaging, but cannot navigate to another host.
import { readFileSync } from 'node:fs';
import { createHash } from 'node:crypto';

const file = name => readFileSync('../apps/caltrain/deck/'+name,'utf8');
const {message} = JSON.parse(file('deck.json'));
if (message!=='deck-ready') throw Error('Unexpected deck acknowledgement');
const script = `
  parent.postMessage('deck-ready','*');
  addEventListener('pointerdown',()=>parent.postMessage('deck-tapped','*'));
  document.getElementById('deck-status').onclick=()=>
    parent.postMessage({protocol:'fixture',request:'status'},'*');
  document.getElementById('deck-navigate').onclick=()=>
    parent.postMessage('attacker-navigating','*');
`;
export const hash = createHash('sha256').update(script).digest('base64');
export const html = file('index.html')
  .replace(/<script\b[^>]*>[\s\S]*?<\/script>/g,'')
  .replace('<link rel="stylesheet" href="deck.css">','<style>'+file('deck.css')+'</style>')
  + '<script>'+script+'</script>';

const {colors}=JSON.parse(readFileSync('../kernel/tables/schema.json','utf8'));
const used=['secondary-label','tertiary-label','fill','secondary-fill','separator',
  'system-gray','secondary-grouped-background','grouped-background'];
export const theme='html{'+colors.filter(([name])=>used.includes(name))
  .map(([name,,,,day,night])=>'--exact-'+name+':light-dark('+day+','+night+')').join(';')+'}';

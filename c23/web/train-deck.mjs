// Embed the fixture's original markup and stylesheet in a sandbox with
// an opaque origin. Resolve its module's one JSON result during the build.
// The guest can test messaging, but cannot navigate to another host.
import { readFileSync } from 'node:fs';
import { createHash } from 'node:crypto';
import { join } from 'node:path';

export function bundledDeck(root) {
  const file = name => readFileSync(join(root, 'deck', name), 'utf8');
  const {message} = JSON.parse(file('deck.json'));
  if (typeof message !== 'string' || !message) throw Error('Invalid bundled frame message');
  const script = `
  parent.postMessage(${JSON.stringify(message).replaceAll('<', '\\u003c')},'*');
  addEventListener('pointerdown',()=>parent.postMessage('deck-tapped','*'));
  document.getElementById('deck-status').onclick=()=>
    parent.postMessage({protocol:'fixture',request:'status'},'*');
  document.getElementById('deck-navigate').onclick=()=>
    parent.postMessage('attacker-navigating','*');
`;
  const hash = createHash('sha256').update(script).digest('base64');
  const html = file('index.html')
    .replace(/<script\b[^>]*>[\s\S]*?<\/script>/g,'')
    .replace('<link rel="stylesheet" href="deck.css">', () => '<style>'+file('deck.css')+'</style>')
    + '<script>'+script+'</script>';
  return {hash, html, message};
}

const {colors}=JSON.parse(readFileSync('../kernel/tables/schema.json','utf8'));
const used=['secondary-label','tertiary-label','fill','secondary-fill','separator',
  'system-gray','secondary-grouped-background','grouped-background'];
export const theme='html{'+colors.filter(([name])=>used.includes(name))
  .map(([name,,,,day,night])=>'--exact-'+name+':light-dark('+day+','+night+')').join(';')+'}';

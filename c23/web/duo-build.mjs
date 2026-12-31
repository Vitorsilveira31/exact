import {existsSync,readFileSync,realpathSync} from 'node:fs';
import {createHash} from 'node:crypto';
import {join,sep} from 'node:path';

// Only compiler-confirmed literals can add a script hash to the host policy.
// Read the actual document passed to the view, including Contract escapes.
function guestHash(flags,ex,read) {
  let hash;
  for (const [,node,slot] of flags.matchAll(/^#define EX_GUIDE_PAGE_(\d+) (\d+)$/gm)) {
    const i=Number(node), j=Number(slot);
    if (read(ex.ex_tag(i))!=='guide-list' || read(ex.ex_style_key(i,j))!=='page')
      throw Error('Invalid guide page binding');
    const page=read(ex.ex_style_value(i,j));
    let count=0, inline=false, script='';
    new HTMLRewriter().on('script',{
      element(el) {
        ++count;
        inline=el.namespaceURI==='http://www.w3.org/1999/xhtml' && !Array.from(el.attributes).length;
      },
      text(chunk) { script+=chunk.text; },
    }).transform(page);
    if (count!==1 || !inline || !script) continue;
    const next=createHash('sha256').update(script.replace(/\r\n?/g,'\n')).digest('base64');
    if (hash && hash!==next) throw Error('Expected one guide script');
    hash=next;
  }
  return hash;
}

export function guideAssets(root,flags,ex,read) {
  const base=realpathSync(root)+sep;
  function file(path) {
    const source=realpathSync(join(base,path));
    if (!source.startsWith(base)) throw Error('Guide asset outside app');
    return readFileSync(source,'utf8');
  }
  const forma=existsSync(join(base,'app.forma')) ? file('app.forma') : '';
  const icons={};
  for (const [,name,asset] of forma.matchAll(/^  (icon\.\w+) = icon\(sf "[^"]+", svg "(icons\/\w+\.svg)"\)$/gm)) {
    const path=file('assets/'+asset).match(/\bd="([\d,.\-\sA-Za-z]+)"/)?.[1];
    if (!path) throw Error('Missing icon path for '+name);
    icons[name]=path;
  }
  const theme=Object.fromEntries(
    Array.from(forma.matchAll(/^  (pane\.[a-z.]+) = (light-dark\(.+\))$/gm),m=>[m[1],m[2]]));
  const {colors}=JSON.parse(readFileSync('../kernel/tables/schema.json','utf8'));
  const roles=colors.filter(([name])=>/^(?:label|background|separator|fill|secondary-|tertiary-|quaternary-|grouped-|system-)/.test(name));
  const css='html{'+roles.map(([name,,,,day,night])=>'--exact-'+name+':light-dark('+day+','+night+')').join(';')+'}'+
    readFileSync('web/duo.css','utf8');
  return {icons,theme,css,hash:guestHash(flags,ex,read)};
}

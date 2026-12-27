import {readFileSync} from 'node:fs';
import {createHash} from 'node:crypto';

const file = path=>readFileSync('../apps/duo-lab/'+path,'utf8');
const forma = file('app.forma');

// Include only the path data of the three local icons in the manifest.
export const icons={};
for (const [,name,asset] of forma.matchAll(/^  (icon\.\w+) = icon\(sf "[^"]+", svg "(icons\/\w+\.svg)"\)$/gm)) {
  const path=file('assets/'+asset).match(/\bd="([\d,.\-\sA-Za-z]+)"/)?.[1];
  if (!path) throw Error('Missing icon path for '+name);
  icons[name]=path;
}

export const theme=Object.fromEntries(
  Array.from(forma.matchAll(/^  (pane\.[a-z.]+) = (light-dark\(.+\))$/gm),m=>[m[1],m[2]]));

const {colors}=JSON.parse(readFileSync('../kernel/tables/schema.json','utf8'));
const roles=colors.filter(([name])=>/^(?:label|background|separator|fill|secondary-|tertiary-|quaternary-|grouped-|system-)/.test(name));
export const css='html{'+roles.map(([name,,,,day,night])=>'--exact-'+name+':light-dark('+day+','+night+')').join(';')+'}'+
  readFileSync('web/duo.css','utf8');

// Hash the literal, offline guest document's one inline script. Do not
// grant permission for arbitrary inline scripts in the host or its frames.
const lines=file('native-views.contract').split('derive guest = [')[1].split('].join(')[0];
const guest=Array.from(lines.matchAll(/`([^`]+)`/g),m=>m[1]).join('\n');
const script=guest.match(/<script>([\s\S]*?)<\/script>/)?.[1];
if (!script) throw Error('Missing safe area guest script');
export const hash=createHash('sha256').update(script).digest('base64');

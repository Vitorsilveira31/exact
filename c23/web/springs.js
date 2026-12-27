// Resting springs use the same duration and CSS interpolation bound as
// motion/src/spring.rs and web/src/height_drag.rs. The initial displacement
// is one, with no initial velocity. No native motion library is required.
function curve(stiffness,damping,mass) {
  const alpha=damping/(2*mass), squared=stiffness/mass, disc=alpha*alpha-squared;
  if (!(stiffness>0 && damping>=0 && mass>0) ||
      ![stiffness,damping,mass,alpha,squared,disc].every(Number.isFinite))
    throw Error('Invalid spring parameters');
  let sample;
  if (disc < -squared*1e-12) {
    const omega=Math.sqrt(-disc), b=alpha/omega;
    sample=t=>{
      const decay=Math.exp(-alpha*t), sin=Math.sin(omega*t);
      return [decay*(Math.cos(omega*t)+b*sin),-decay*(alpha*b+omega)*sin];
    };
  } else if (Math.abs(disc)<=squared*1e-12) {
    sample=t=>{
      const decay=Math.exp(-alpha*t), position=1+alpha*t;
      return [decay*position,decay*(alpha-alpha*position)];
    };
  } else {
    const root=Math.sqrt(disc), slow=-squared/(alpha+root), fast=-alpha-root;
    sample=t=>{
      const e=Math.exp(slow*t), diff=-e*Math.expm1((fast-slow)*t)/(slow-fast);
      return [e-slow*diff,slow*(e-slow*diff-Math.exp(fast*t))];
    };
  }
  let step=0;
  for (;step<2400;++step) {
    const [offset,speed]=sample(step/240);
    if (Math.abs(offset)<.001 && Math.abs(speed)<.001) break;
  }
  const duration=step/240, acceleration=squared+damping/mass*Math.sqrt(squared);
  const count=Math.max(1,Math.ceil(duration*Math.sqrt(acceleration/(8*(.49/400)))));
  if (!(count<=8192)) throw Error('Spring exceeds 8192 CSS segments');
  let stops='linear(0';
  for (let i=1;i<=count;++i) {
    const progress=1-sample(duration*i/count)[0];
    if (!Number.isFinite(progress)) throw Error('Invalid spring sample');
    stops+=','+progress.toFixed(6);
  }
  return duration+'s '+stops+' 100%,1 100%)';
}

// Only top-level commas separate properties. Preserve other CSS functions
// (notably cubic-bezier and steps) beside a spring.
// motion/src/transition.rs accepts a property name, never a second easing.
const properties=[
  'all','none','border-color','filter','transform','d','translate','scale','rotate','opacity',
  'height','stroke-dashoffset','r','color','background-color','fill','stroke','cx','cy','x','y',
  'rx','ry','border-top-color','border-right-color','border-bottom-color','border-left-color',
  'box-shadow','font-weight','font-stretch','font-variation-settings',
];
function springRow(row) {
  if (!/-exact-spring\(/i.test(row)) return row;
  const match=/(?:^|[ \t\n\f\r])-exact-spring\(([^()]*)\)(?=$|[ \t\n\f\r])/i.exec(row);
  if (!match) throw Error('Invalid spring');
  const args=match[1].trim() ? match[1].split(',').map(x=>x.trim()) : ['100','10','1'];
  if (args.length!==3 || !args.every(x=>/^[+-]?(?:\d*\.)?\d+(?:e[+-]?\d+)?$/i.test(x)))
    throw Error('Expected stiffness, damping and mass');
  const times=[];
  let property='';
  for (const word of row.replace(match[0],' ').split(/[ \t\n\f\r]+/)) {
    if (!word) continue;
    if (/^[+-]?(?:\d*\.)?\d+(?:e[+-]?\d+)?m?s$/i.test(word)) times.push(word);
    else if (!property && /^[a-z-]+$/i.test(word) && properties.includes(word.toLowerCase()))
      property=word.toLowerCase();
    else throw Error('Invalid spring transition');
  }
  if (times.length>2 || (times.length && parseFloat(times[0])!==0) ||
      (times[1] && !(Number.isFinite(parseFloat(times[1])) && parseFloat(times[1])>=0)))
    throw Error('A spring derives its duration and requires a nonnegative delay');
  const css=curve(...args.map(Number));
  return property==='none' ? 'none' : [property,css,times[1]].filter(Boolean).join(' ');
}

let cache;
export function transitionCss(value) {
  value=value.replace(/(^|[, \t\n\f\r])-exact-tint-color(?=$|[, \t\n\f\r])/gi,'$1color');
  if (!/-exact-spring\(/i.test(value)) return value;
  if (cache?.has(value)) return cache.get(value);
  const rows=[];
  let depth=0,start=0;
  for (let i=0;i<value.length;++i) {
    if (value[i]==='(') ++depth;
    else if (value[i]===')') --depth;
    else if (value[i]===',' && !depth) {
      rows.push(value.slice(start,i).trim());
      start=i+1;
    }
    if (depth<0) throw Error('Unbalanced transition');
  }
  rows.push(value.slice(start).trim());
  if (depth || rows.length>8 || rows.some(x=>!x)) throw Error('Invalid transition list');
  if (rows.length>1 && rows.some(row=>/(?:^|[ \t\n\f\r])none(?=$|[ \t\n\f\r])/i.test(row)))
    throw Error('Expected none as the only transition property');
  const css=rows.map(springRow).join(',');
  cache??=new Map();
  if (cache.size===16) cache.delete(cache.keys().next().value);
  cache.set(value,css);
  return css;
}

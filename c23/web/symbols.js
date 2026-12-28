// Project the same SVG before and after WebAssembly activation. Design
// icons are image masks: never install arbitrary local markup in the DOM.
export function symbolParts(name,art,duo=false) {
  const attrs={viewBox:'0 0 24 24',width:'1em',height:'1em','aria-hidden':'true'};
  if (art?.mask) {
    attrs.mask='url('+art.mask+') center/contain no-repeat';
    return [attrs,'rect',{width:'100%',height:'100%',fill:'currentColor'}];
  }
  const local=duo && name.startsWith('symbol:icon.');
  const filled=local || name.endsWith('.fill') || name.endsWith('-fill');
  const path={fill:filled ? 'currentColor' : 'none',stroke:filled ? 'none' : 'currentColor',
    'stroke-width':'2','stroke-linecap':'round','stroke-linejoin':'round',d:art||''};
  if (local) path['fill-rule']='evenodd';
  return [attrs,'path',path];
}

// Emit only the named colours used by this app. The two RGB columns are
// the default fallback pair from kernel/style/src/style/roles.rs. CSS
// system keywords and a control's inherited AccentColor remain native.
export function browserRoles(colors,wasm) {
  const roles={};
  for (const [name,,native,,day,night,neutralDay,neutralNight] of colors) {
    if (name==='LinkText' && wasm.includes(name))
      roles[name]='var(--exact-linktext,var(--exact-accent,light-dark('+neutralDay+','+neutralNight+')))';
    const role='-exact-'+name;
    if (!/^[a-z]/.test(name) || !wasm.includes(role)) continue;
    let fallback='light-dark('+day+','+night+')';
    if (native==='@tint') {
      const ink=name==='link' ? 'light-dark('+neutralDay+','+neutralNight+')' : 'AccentColor';
      fallback='var(--exact-accent,'+ink+')';
    }
    roles[role]='var(-'+role+','+fallback+')';
  }
  return Object.keys(roles).length ? roles : null;
}

// A shorthand border already handles separators. Do not alter the
// document's colour scheme for a bare link or that shorthand alone.
export function usesRolePair(ex,read,indices,roles) {
  if (!roles) return false;
  const paired=value=>Object.hasOwn(roles,value) && roles[value].includes('light-dark(');
  return indices.some(i=>{
    if (paired(read(ex.ex_color(i)))) return true;
    for (let j=0;j<ex.ex_style_count(i);++j) {
      const key=read(ex.ex_style_key(i,j));
      if ((key.endsWith('-color') || ['background','fill','stroke','color'].includes(key)) &&
          paired(read(ex.ex_style_value(i,j)))) return true;
    }
    return false;
  });
}

import {template} from './motion.mjs';

// Match tab_keys.rs for a document with supplied toolbar or grid keys.
// All composite roles bound the nearest group, even in a nested widget.
function keyboardRules(rows,grid) {
  const rules={};
  for (const {role,memberTags,memberRoles,scope,axis,orientation,press,tabEntry} of rows) {
    if (role==='grid' && !grid) continue;
    const members=memberRoles.map(name=>'[role='+name+']');
    const selector=role==='toolbar' ? '[tabindex]' : role==='grid' ?
      [...members,'td','th'].join(',') : (memberTags.length ? memberTags : members).join(',');
    const row=rules[role]={axis,selector};
    if (scope==='children') row.direct=true;
    if (orientation) row.orient=true;
    if (press) row.press=true;
    if (tabEntry) row.entry=tabEntry;
  }
  return JSON.stringify(rules);
}

export function widgetKeys(indices,role,project,schema,fieldset,parent) {
  const toolbars=new Map();
  let grid=false;
  for (const i of indices) {
    const name=role(i);
    if ((name==='grid' || name==='toolbar') && 'data-exact-arrows' in project(i).attrs) {
      if (name==='grid') grid=true;
      else toolbars.set(i,0);
    }
  }
  if (!grid && !toolbars.size) return '';
  // A single fixed stop needs no arrow keys. Fields and selects retain
  // their own navigation and nested groups own their own members.
  const groups=new Set(schema().roles.map(row=>row.role));
  const owners=[];
  let enabled=grid,activate=false;
  for (const i of indices) {
    const owner=owners[i]=groups.has(role(i)) ? i : owners[parent(i)];
    const {name,attrs}=project(i);
    const press='data-exact-press' in attrs;
    if (press) activate=true;
    if (!toolbars.has(owner)) continue;
    if (press || name==='button' || name==='summary' || (name==='a' && attrs.href) ||
        (name==='input' && attrs.type==='checkbox')) {
      if (toolbars.get(owner)) enabled=true;
      toolbars.set(owner,1);
    }
  }
  if (!enabled) return '';
  const parts=['widgets','ends','guarded','roving'];
  if (grid) parts.push('grid');
  let recovery=template('tab-recovery',parts);
  if (grid) recovery=recovery.replace('/*grid-keys*/',template('grid-keys',[]));
  if (!fieldset) recovery=recovery.replace(':disabled:not(fieldset)',':disabled');
  const keys=template('tab-keys',parts);
  const press=activate ? template('press-keys',[])+'(document);' : '';
  const rules=keyboardRules(schema().roles,grid);
  return '\n;'+press+'(()=>{const root=document,rules='+rules+';'+recovery+keys+'})();';
}

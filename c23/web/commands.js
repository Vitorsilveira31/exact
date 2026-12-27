// Run local presentation commands only after the new view is mounted.
// Pop before synchronous focus/blur listeners can re-enter the host.
export function deliverCommands(ex,read,doc) {
  for (let kind; (kind=read(ex.ex_effect_kind()));) {
    const args=JSON.parse(read(ex.ex_effect_args()));
    ex.ex_effect_pop();
    if (kind==='focus') {
      if (args.id===undefined) doc.defaultView?.focus();
      else doc.getElementById(args.id)?.focus?.();
    } else if (kind==='blur') {
      const active=doc.activeElement;
      if (active && active!==doc.body && doc.body.contains(active) &&
          (args.id===undefined || active.id===args.id)) active.blur?.();
    } else if (kind==='setScheme') {
      if (['light','dark','system'].includes(args.scheme))
        doc.documentElement.style.colorScheme=args.scheme==='system' ? '' : args.scheme;
    } else {
      // Unprivileged pages can notify an embedding host without initiating
      // navigation, requesting permissions or touching the system clipboard.
      doc.dispatchEvent(new CustomEvent('exact-command',{detail:{kind,args}}));
    }
  }
}

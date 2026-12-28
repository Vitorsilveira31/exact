// The elements under a file drag that hear it, the innermost first. The browser enters an element
// before it leaves the last one, so only a leave of the newest element ends the drag here.
let dragAt, dragOver = [];
function dragTo(event, at, taker) {
  const past = dragOver, path = [];
  let drops;
  for (let n = dragAt = at; n; n = n.parentElement) if (n._drag/*modal{*/ && !n.closest('[inert]')/*}else{*//*}modal*/) {
    /*accept{*/// The nearest target decides, as on the other hosts.
    const {drop} = n._drag, fits = !drop || dropFits(event, n);
    if (drop) drops ??= fits;
    if (fits) path.push(n);/*}else{*/path.push(n);
    drops ||= n._drag.drop;/*}accept*/
  }
  dragOver = drops ? path : [];
  const send = (n, type) => n._drag[type]?.(/*record{*/readDrop(event, n)/*}else{*/{target: n, stopPropagation() {}}/*}record*/);
  for (const n of past) if (n !== taker && !dragOver.includes(n)) send(n, 'dragleave');
  for (const n of [...dragOver].reverse()) if (!past.includes(n)) send(n, 'dragenter');
}
const dragLeft = e => { if (e.target === dragAt) dragTo(e, null); };
if (!r._dragged) {
  r._dragged = true;
  r.addEventListener('dragenter', e => {
    if (!e.dataTransfer/*text{*//*}else{*/?.types.includes('Files')/*}text*/) return;
    // An action can replace this element. Its leave then no longer passes through the page.
    e.target.addEventListener('dragleave', dragLeft);
    dragTo(e, e.target);
  }, true);
  r.addEventListener('drop', e => {
    let taker = e.dataTransfer/*accept{*//*}else{*/?.files.length/*}accept*/ ? e.target : null;
    while (taker && (!taker._drag?.drop/*modal{*/ || taker.closest('[inert]')/*}else{*//*}modal*/)) taker = taker.parentElement;
    /*accept{*/if (taker && !dropFits(e, taker)) taker = null;/*}else{*//*}accept*/
    if (dragAt) dragTo(e, null, taker);
  }, true);
}

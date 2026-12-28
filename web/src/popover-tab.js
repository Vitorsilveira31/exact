r._cycleTab=(from,e)=>{
  const panel=from.closest?.('[popover]:popover-open,dialog:modal');
  if(panel?.dataset.uiFocusCycle!=='true'||!r.contains(panel))return;
  // Chromium gives an editor without a tabindex the value -1, and Tab still reaches it.
  const index=n=>n.isContentEditable&&!n.hasAttribute('tabindex')?0:n.tabIndex;
  const stops=[...panel.querySelectorAll('a[href],button,input,select,textarea,summary,[tabindex],[contenteditable]')]
    .filter(n=>index(n)>=0&&!n.matches(':disabled')&&!n.closest('[inert]')&&n.closest('[popover]')===panel
      &&n.getClientRects().length&&getComputedStyle(n).visibility==='visible')
    .sort((a,b)=>(index(a)||Infinity)-(index(b)||Infinity));
  if(from!==(e.shiftKey?stops[0]:stops.at(-1)))return;
  e.preventDefault();
  if(!e.shiftKey)stops[0].focus();
};
r.addEventListener('keydown',e=>{
  if(e.key!=='Tab'||e.ctrlKey||e.altKey||e.metaKey||e.isComposing||e.defaultPrevented)return;
  r._cycleTab(e.target,e);
});

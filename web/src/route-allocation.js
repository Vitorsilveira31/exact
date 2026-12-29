const allocatedRoutes = new Map();
let allocationFullscreenRoutes;
let allocationObserver, allocationQueued = false, allocationRecord, allocationStopped = false;
const allocationSize = new ResizeObserver(scheduleAllocation);
const allocationRoot = r.getRootNode();
const allocationModalOrder = new WeakMap();
let allocationOpened = 0;
/* A dialog can block a pane without moving it. Track the order in which
   dialogs actually open, including when one opens from another’s event handler. */
const allocationChanges = new MutationObserver(records => {
  for (const {target, attributeName, oldValue} of records) {
    if (attributeName === 'open' && oldValue === null && target.localName === 'dialog') {
      allocationModalOrder.set(target, ++allocationOpened);
    }
  }
  scheduleAllocation();
});
allocationChanges.observe(allocationRoot, {
  subtree: true,
  attributeOldValue: true,
  attributeFilter: ['open', 'inert']
});

function routeAllocation(node, row) {
  const id = row.allocation ?? row.attrs?.['data-exact-visit'];
  if (id == null) {
    if (allocatedRoutes.has(node)) return routeAllocationRemove(node);
    /* An ancestor can hide a pane without resizing it. */
    if (!allocationQueued && node.firstElementChild) {
      for (const pane of allocatedRoutes.keys()) if (node.contains(pane)) return scheduleAllocation();
    }
    return;
  }
  if (allocationStopped) return;
  if (!allocatedRoutes.has(node)) allocationSize.observe(node);
  allocatedRoutes.set(node, String(id));
  scheduleAllocation();
}

function routeAllocationRemove(node) {
  for (const pane of allocatedRoutes.keys()) if (node.contains(pane)) {
    allocatedRoutes.delete(pane);
    allocationSize.unobserve(pane);
  }
  scheduleAllocation();
}

function publishAllocation(visible) {
  const order = dialog => allocationModalOrder.get(dialog) ?? 0;
  let modal = allocationRoot.activeElement?.closest('dialog:modal');
  for (const dialog of allocationRoot.querySelectorAll('dialog:modal')) {
    if (!modal || order(dialog) > order(modal)) modal = dialog;
  }
  allocationFullscreenRoutes ??= new Set(routeRows.filter(row => row.presentation === 'fullscreen')
    .map(row => row.name));
  const covers = new Set();
  for (const [node, id] of allocatedRoutes) {
    if (node.getAttribute('navigationpresentation') === 'fullscreen') covers.add(id);
  }
  const entries = [];
  for (const [visit, name] of nav.stack) {
    const id = String(visit), node = visible.get(id);
    if (covers.has(id) || allocationFullscreenRoutes.has(name)) entries.length = 0;
    if (!node?.isConnected || !node.checkVisibility({visibilityProperty: true})) continue;
    const interactive = (!modal || modal.contains(node)) && !node.closest('[inert]')
      && getComputedStyle(node).getPropertyValue('interactivity') !== 'inert';
    entries.push({id, interactive, width: node.getBoundingClientRect().width});
  }
  const record = JSON.stringify({entries});
  if (record !== allocationRecord) {
    allocationRecord = record;
    worldApplyRecord('exact.navigation', record);
  }
}

function scheduleAllocation() {
  if (allocationQueued || allocationStopped || document.hidden) return;
  allocationQueued = true;
  queueMicrotask(() => {
    allocationQueued = false;
    if (allocationStopped || document.hidden) return;
    allocationObserver?.disconnect();
    const visible = new Map();
    /* Notify when a pane goes from touching a clip edge to showing visible area. */
    const observer = allocationObserver = new IntersectionObserver(entries => {
      if (allocationObserver !== observer || document.hidden) return;
      for (const {target, intersectionRect: rect} of entries) {
        const id = allocatedRoutes.get(target);
        if (rect.width && rect.height) visible.set(id, target);
        else if (visible.get(id) === target) visible.delete(id);
      }
      publishAllocation(visible);
    }, {threshold: 1e-30});
    for (const node of allocatedRoutes.keys()) observer.observe(node);
    if (!allocatedRoutes.size) publishAllocation(visible);
  });
}

function stopAllocation() {
  allocationStopped = true;
  allocationObserver?.disconnect();
  allocationObserver = undefined;
  allocationSize.disconnect();
  allocationChanges.disconnect();
  allocatedRoutes.clear();
  allocationLife.abort();
}
const allocationLife = new AbortController(), allocationOptions = {signal: allocationLife.signal};
worldExact.surfaceRecord = (name, json) => {
  if (name !== 'exact.navigation') worldApplyRecord(name, json);
};
document.addEventListener('visibilitychange', scheduleAllocation, allocationOptions);
r.addEventListener('exact-retire', stopAllocation, allocationOptions);
addEventListener('pagehide', e => { if (!e.persisted) stopAllocation(); }, allocationOptions);

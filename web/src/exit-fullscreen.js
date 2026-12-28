async function leaveFullscreen() {
  const node = r.getRootNode().fullscreenElement/*page{*/ ?? document.fullscreenElement/*}else{*//*}page*/;
  if (!node || !r.contains(node)/*page{*/ && node !== document.documentElement/*}else{*//*}page*/) return;
  try {
    await node.ownerDocument.exitFullscreen();
  } catch (error) {
    console.warn('exitFullscreen failed', error);
  }
}

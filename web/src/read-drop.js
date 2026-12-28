function readDrop(event/*drag{*/, node = event.currentTarget/*}else{*//*}drag*/) {
  // Capture the files while the browser still allows access to the transfer.
  const /*drag{*//*}else{*/node = event.currentTarget, /*}drag*/box = node.getBoundingClientRect();
  const {clientX, clientY, shiftKey, ctrlKey, altKey, metaKey, dataTransfer} = event;
  return {
    target: node, files: Array.from(dataTransfer.files), types: Array.from(dataTransfer.types),
    offsetX: clientX - box.left - node.clientLeft, offsetY: clientY - box.top - node.clientTop,
    clientX, clientY, shiftKey, ctrlKey, altKey, metaKey, dropEffect: dataTransfer.dropEffect,/*drag{*/ picked: [], stopPropagation() {},/*}else{*//*}drag*/
    /*text{*/items: event.type === 'drop' ? dropText(event, node).map((type, i) => [i, type, dataTransfer.getData(type)]) : [],/*}else{*//*}text*/
  };
}

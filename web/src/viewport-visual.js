function watchVisualViewport(changed) {
  const view = visualViewport, events = ["resize", "scroll"];
  for (const e of events) view.addEventListener(e, changed);
  return {
    read: () => [view.width, view.height, view.offsetLeft, view.offsetTop, view.scale],
    close() {
      for (const e of events) view.removeEventListener(e, changed);
    },
  };
}

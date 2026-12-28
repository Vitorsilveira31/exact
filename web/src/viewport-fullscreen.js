function watchFullscreen(changed) {
  document.addEventListener("fullscreenchange", changed);
  return {
    read: () => !!document.fullscreenElement,
    refresh() {},
    close: () => document.removeEventListener("fullscreenchange", changed),
  };
}

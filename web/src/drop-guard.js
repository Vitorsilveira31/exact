// The browser opens a file that no element takes, and leaves the app. A file input takes its own.
if (!r._dropGuard) {
  r._dropGuard = true;
  for (const type of ['dragover', 'drop']) (r === document.body ? window : r).addEventListener(type, e => {
    if (e.defaultPrevented || !e.dataTransfer?.types.includes('Files') ||
      e.composedPath()[0].closest?.('input[type=file]')) return;
    e.preventDefault();
    e.dataTransfer.dropEffect = 'none';
  });
}

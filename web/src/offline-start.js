addEventListener('load', async () => {
  const workers = navigator.serviceWorker, failed = why => console.error('This version of the site is not stored for use offline. ' + why);
  if (!workers) return failed('Use HTTPS and a browser with service workers.');
  const site = await workers.register('/exact-offline.js').catch(failed);
  const changed = ({target}) => target.state === 'redundant' && failed('A file could not be stored. The next visit tries again.');
  const watch = () => site?.installing?.addEventListener('statechange', changed, {once: true});
  site?.addEventListener('updatefound', watch);
  watch();
});

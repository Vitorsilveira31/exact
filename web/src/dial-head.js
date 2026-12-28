// A row holds the storage key, the custom property and the value to show for a saved one.
(() => {
  for (const [key, name, shown] of [KEPT_DIALS]) {
    try {
      const text = localStorage.getItem(key);
      if (text === null) continue;
      let saved;
      try { saved = JSON.parse(text); } catch {}
      if (!Number.isFinite(saved)) throw 'What was saved is not a number.';
      document.documentElement.style.setProperty(name, shown(saved));
    } catch (error) { console.error('Cannot read the kept ' + key, error); }
  }
})();

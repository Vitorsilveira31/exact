// Validate at publish time, as in web/src/web_settings.rs. Only the
// selected destination and legacy paths belong in the browser bundle.
function record(value, label, allowed) {
  if (value === null || typeof value !== 'object' || Array.isArray(value))
    throw Error(label + ' needs an object');
  if (allowed) for (const key of Object.keys(value))
    if (!allowed.includes(key)) throw Error(label + ' has unknown field ' + key);
}

export function settingsPlan(manifest, names) {
  if (!Object.hasOwn(manifest, 'web_settings')) return false;
  const config = manifest.web_settings;
  record(config, 'web_settings', ['namespace','version','slots']);
  const {version, slots, namespace = manifest.app?.id} = config;
  if (!Number.isInteger(version) || version < 1 || version > 4294967295)
    throw Error('web_settings.version needs a positive 32-bit integer');
  if (typeof namespace !== 'string' || !namespace || /[^A-Za-z0-9._-]/.test(namespace))
    throw Error('web_settings.namespace needs letters, digits, dots, hyphens or underscores');
  record(slots, 'web_settings.slots');
  if (!Object.keys(slots).length) throw Error('web_settings.slots needs at least one root persisted state');
  const plan = names.map(() => null);
  for (const [name, slot] of Object.entries(slots)) {
    const label = 'web_settings.slots.' + name;
    const i = names.indexOf(name);
    if (i < 0 || name.startsWith('#dial.')) throw Error(label + ' must name a root state declared persist');
    record(slot, label, ['scope','from']);
    const {scope = 'origin', from = []} = slot;
    if (scope !== 'origin' && scope !== 'window') throw Error(label + '.scope needs origin or window');
    if (!Array.isArray(from)) throw Error(label + '.from needs an array of legacy keys');
    const sources = from.map(source => {
      record(source, label + '.from', ['key','path']);
      const {key, path = []} = source;
      if (typeof key !== 'string' || !key || key.startsWith('exact:settings:'))
        throw Error(label + '.from needs a legacy key outside the stable settings namespace');
      if (!Array.isArray(path) || path.some(field => typeof field !== 'string'))
        throw Error(label + '.from.path needs an array of field names');
      return [key, path];
    });
    plan[i] = {key: 'exact:settings:' + namespace + ':' + version + ':' + name};
    if (scope === 'window') plan[i].tab = true;
    if (sources.length) plan[i].sources = sources;
  }
  return plan;
}

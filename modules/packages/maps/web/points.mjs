const HEX = '#[0-9a-f]{6}([0-9a-f]{2})?';
const COLOR = RegExp(`^(accentcolor|${HEX}|light-dark\\(\\s*${HEX}\\s*,\\s*${HEX}\\s*\\))$`, 'i');

// The points of a GeoJSON file (RFC 7946), each with its own ID.
export function readPoints(text) {
  let file;
  try {
    file = JSON.parse(text);
  } catch {
    throw Error('This is no JSON file');
  }
  if (file?.type !== 'FeatureCollection' || !Array.isArray(file.features)) {
    throw Error('Use a GeoJSON FeatureCollection of points');
  }
  const ids = new Set();
  return file.features.map((feature, index) => {
    const at = 'Feature ' + (index + 1);
    if (feature?.type !== 'Feature' || feature.geometry?.type !== 'Point') throw Error(at + ' is no point');
    const [longitude, latitude] = feature.geometry.coordinates ?? [];
    if (!(Number.isFinite(longitude) && Number.isFinite(latitude) && Math.abs(longitude) <= 180 && Math.abs(latitude) <= 90)) {
      throw Error(at + ' needs coordinates in degrees, the longitude first');
    }
    const id = Number.isSafeInteger(feature.id) ? String(feature.id) : feature.id;
    if (typeof id !== 'string' || !id.trim() || ids.has(id)) {
      throw Error(at + ' needs an id of its own beside its geometry, a text or a whole number');
    }
    ids.add(id);
    // The worker gets a copy without the other properties.
    const shown = { type: 'Feature', properties: { id }, geometry: { type: 'Point', coordinates: [longitude, latitude] } };
    return { shown, properties: feature.properties ?? {} };
  });
}

// MapLibre draws all points of a file from one source, so none has an element of its own.
class PointsView extends MapView {
  constructor(options) {
    super(options);
    this.map.on('styleimagemissing', ({ id }) => this.number(id));
    this.map.on('click', event => this.press(event));
    this.map.on('mousemove', ({ point }) => {
      this.map.getCanvas().style.cursor = this.at(point) ? 'pointer' : '';
    });
  }

  setProps(props) {
    const next = new Map();
    try {
      for (const { src, cluster, color, filter } of props.points ?? []) {
        if (next.has(src)) throw Error(`Give each map-points its own src. Two have ${src}`);
        if (!COLOR.test(color ?? 'AccentColor')) {
          throw Error('Use AccentColor, a color such as #d42e12 or a light-dark() of two for map-points');
        }
        next.set(src, { url: this.address(src), src, cluster: !!cluster, color: color ?? 'AccentColor', filter });
      }
    } catch (error) {
      if (!this.sets) throw error;
      this.events.emit('unavailable', error.message);
      return;
    }
    this.next = next;
    super.setProps(props);
    for (const set of this.sets.values()) if (!set.load) this.load(set);
  }

  // The first step of the map after it has accepted all props.
  setCamera(...camera) {
    const next = this.next;
    // Keep unchanged requests. A replacement can also return to the file still on screen.
    const previous = new Map();
    for (const set of this.sets?.values() ?? []) {
      if (set.points) previous.set(set.src, set);
      else if (next.has(set.src)) {
        next.set(set.src, Object.assign(set, next.get(set.src)));
        if (set.previous && next.has(set.previous.src)) {
          previous.set(set.previous.src, set.previous);
          delete set.previous;
        }
      } else {
        set.load.abort();
        if (set.previous) previous.set(set.previous.src, set.previous);
      }
    }
    for (const [src, set] of previous) {
      const now = next.get(src);
      if (!now) continue;
      previous.delete(src);
      if (now.cluster === set.cluster) next.set(src, Object.assign(set, now));
      else {
        this.drop(set);
        Object.assign(now, { points: set.points, load: set.load });
      }
    }
    // Pair the remaining old and new files in declaration order until each new file is valid.
    const remaining = previous.values();
    for (const set of next.values()) if (!set.load) set.previous = remaining.next().value;
    for (const set of remaining) this.drop(set);
    this.sets = next;
    super.setCamera(...camera);
  }

  address(src) {
    if (Object.hasOwn(this.images, src)) return this.images[src];
    if (src.startsWith('https://')) return src;
    throw Error(`${src} is no file of the app. Write the path of a GeoJSON file under assets/ in the source, or an https:// address`);
  }

  async load(set) {
    const { signal } = set.load = new AbortController();
    try {
      const answer = await fetch(set.url, { signal });
      if (!answer.ok) throw Error('The server answered ' + answer.status);
      const text = await answer.text();
      if (signal.aborted) return;
      set.points = readPoints(text);
      if (set.previous) {
        this.drop(set.previous);
        delete set.previous;
      }
    } catch (error) {
      if (!signal.aborted) this.events.emit('unavailable', `${set.src}: ${error.message}`);
      return;
    }
    if (!signal.aborted && this.styleState === 'ready') this.draw();
  }

  *visible() {
    for (const set of this.sets.values()) {
      if (set.points) yield set;
      else if (set.previous) yield set.previous;
    }
  }

  draw(above = 0) {
    super.draw();
    const { map } = this;
    const layers = [];
    for (const set of this.visible()) {
      const id = 'exact-points-' + set.src;
      const { property } = set.filter ?? {};
      const values = [...new Set(set.filter?.values)].sort();
      const filter = set.filter && JSON.stringify([property, values]);
      const source = map.getSource(id);
      if (!source || set.drawn !== filter) {
        set.drawn = filter;
        const wanted = new Set(values);
        const shown = filter ? set.points.filter(({ properties }) => wanted.has(properties[property])) : set.points;
        const data = { type: 'FeatureCollection', features: shown.map(point => point.shown) };
        if (source) source.setData(data);
        else {
          map.addSource(id, { type: 'geojson', data, cluster: set.cluster, clusterRadius: 50 });
          map.addLayer({
            id, type: 'circle', source: id,
            paint: {
              'circle-radius': ['step', ['coalesce', ['get', 'point_count'], 1], 7, 2, 16, 100, 21, 1000, 27],
              'circle-stroke-color': '#ffffff', 'circle-stroke-width': 2,
            },
          });
          map.addLayer({
            id: id + '-count', type: 'symbol', source: id, filter: ['has', 'point_count'],
            layout: { 'icon-allow-overlap': true, 'icon-ignore-placement': true },
          });
        }
      }
      layers.push(id, id + '-count');
    }
    // A line or an area that came later lies above the points.
    const order = map.getLayersOrder();
    const first = order.length - above - layers.length;
    if (layers.some((id, i) => order[first + i] !== id)) {
      for (const layer of layers) map.moveLayer(layer);
    }
    this.paint();
  }

  // The browser knows the scheme and the accent. A transition tells when one of them changes.
  paint() {
    for (const set of this.visible()) {
      if (!set.probe) {
        set.probe = this.host.ownerDocument.createElement('i');
        set.probe.style.cssText = 'position:absolute;visibility:hidden;transition:color 1ms';
        set.probe.ontransitionend = () => this.paint();
        this.host.shadowRoot.append(set.probe);
      }
      const { style } = set.probe;
      style.color = set.color.toLowerCase() === 'accentcolor' ? 'var(--exact-accent,AccentColor)' : set.color;
      const color = getComputedStyle(set.probe).color;
      if (color === set.drawnColor) continue;
      set.drawnColor = color;
      const id = 'exact-points-' + set.src;
      // A pixel has any color of CSS in the form that MapLibre reads.
      const context = this.canvas(1, 1);
      context.fillStyle = color;
      context.fillRect(0, 0, 1, 1);
      const [red, green, blue, alpha] = context.getImageData(0, 0, 1, 1).data;
      const ink = red * 0.299 + green * 0.587 + blue * 0.114 > 160 ? 'black' : 'white';
      this.map.setPaintProperty(id, 'circle-color', `rgba(${red},${green},${blue},${alpha / 255})`);
      this.map.setLayoutProperty(id + '-count', 'icon-image', ['concat', `exact-count-${ink}-`, ['get', 'point_count_abbreviated']]);
    }
  }

  canvas(width, height) {
    return Object.assign(this.host.ownerDocument.createElement('canvas'), { width, height }).getContext('2d');
  }

  // A picture of a number needs no font from the style.
  number(id) {
    const [, ink, text] = /^exact-count-(black|white)-(.+)$/.exec(id) ?? [];
    if (!text || this.map.hasImage(id)) return;
    const pixelRatio = Math.ceil(devicePixelRatio);
    const [width, height] = [48 * pixelRatio, 20 * pixelRatio];
    const context = this.canvas(width, height);
    context.scale(pixelRatio, pixelRatio);
    context.font = '600 13px system-ui, sans-serif';
    context.textAlign = 'center';
    context.textBaseline = 'middle';
    context.fillStyle = ink;
    context.fillText(text, 24, 10.5);
    this.map.addImage(id, context.getImageData(0, 0, width, height), { pixelRatio });
  }

  // The nearest drawn point or cluster that a finger at the place would touch.
  at({ x, y }) {
    const layers = [...this.visible()].map(set => 'exact-points-' + set.src).filter(id => this.map.getLayer(id));
    if (!layers.length) return;
    const far = ({ geometry }) => {
      const { x: left, y: top } = this.map.project(geometry.coordinates);
      return Math.hypot(left - x, top - y);
    };
    return this.map.queryRenderedFeatures([[x - 8, y - 8], [x + 8, y + 8]], { layers })
      .sort((a, b) => far(a) - far(b))[0];
  }

  async press({ point, originalEvent }) {
    // A marker lies above the points and has the press for itself.
    const feature = originalEvent.target === this.map.getCanvas() && this.at(point);
    if (!feature) return;
    const { source, geometry, properties } = feature;
    if (!properties.cluster) {
      this.events.emit('pointpress', properties.id);
      return;
    }
    let zoom;
    try {
      zoom = await this.map.getSource(source).getClusterExpansionZoom(properties.cluster_id);
    } catch {
      // A filter took the cluster away while the worker looked for it.
      return;
    }
    if (this.sets.size) this.map.easeTo({ center: geometry.coordinates, zoom: Math.min(zoom, 22) });
  }

  drop(set) {
    set.load?.abort();
    set.probe?.remove();
    const id = 'exact-points-' + set.src;
    if (!this.map?.getSource(id)) return;
    this.map.removeLayer(id + '-count');
    this.map.removeLayer(id);
    this.map.removeSource(id);
  }

  destroy() {
    for (const set of this.sets?.values() ?? []) {
      this.drop(set);
      if (set.previous) this.drop(set.previous);
    }
    this.sets = new Map();
    super.destroy();
  }
}

roster.Map = { view: PointsView };

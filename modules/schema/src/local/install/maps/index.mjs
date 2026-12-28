import maplibre from 'maplibre-gl';
import css from 'maplibre-gl/dist/maplibre-gl.css' with { type: 'text' };

function position({ latitude, longitude }) {
  if (Math.abs(latitude) > 90 || Math.abs(longitude) > 180) {
    throw Error('MapCoordinate needs latitude in [-90,90] and longitude in [-180,180]');
  }
  return [longitude, latitude];
}

function same(a, b) {
  return a?.[0] === b[0] && a[1] === b[1];
}

/*layers*/
function keyed(items) {
  const result = new Map();
  for (const item of items) {
    if (!item.id.trim() || result.has(item.id)) throw Error('Give each map item a unique id');
    result.set(item.id, item);
  }
  return result;
}

function overlay(item) {
  if (!item.id.trim()) throw Error('Give each overlay a nonempty id');
  const polygon = 'fillColor' in item;
  const points = item.coordinates.map(position);
  if (new Set(points.map(String)).size < (polygon ? 3 : 2)) {
    throw Error(polygon ? 'Give MapPolygon three distinct points' : 'Give MapPolyline two distinct points');
  }
  if (polygon && !same(points.at(-1), points[0])) points.push(points[0]);
  const hex = /^#[0-9a-f]{6}([0-9a-f]{2})?$/i;
  if (!hex.test(item.color) || (polygon && !hex.test(item.fillColor)) || item.width <= 0) {
    throw Error('Use #rrggbb or #rrggbbaa colors and a positive stroke width');
  }
  const geometry = polygon
    ? { type: 'Polygon', coordinates: [points] }
    : { type: 'LineString', coordinates: points };
  const id = 'exact-' + geometry.type + '-' + item.id;
  const layers = [];
  if (polygon) {
    layers.push({
      id: 'fill-' + id, type: 'fill', source: id,
      paint: { 'fill-color': item.fillColor },
    });
  }
  layers.push({
    id, type: 'line', source: id,
    paint: { 'line-color': item.color, 'line-width': item.width },
  });
  return { id, layers, points, data: { type: 'Feature', properties: {}, geometry } };
}

/*layers*/
class MapView {
  constructor({ element, props, events, implementation }) {
    this.style = props.styleUrl === undefined && implementation?.styleUrl;
    this.events = events;
    /*layers*/
    this.markers = new Map();
    this.images = implementation?.images ?? {};
    /*layers*/
    this.host = element.ownerDocument.createElement('div');
    this.host.style.height = '100%';
    element.append(this.host);
    const root = this.host.attachShadow({ mode: 'open' });
    const style = element.ownerDocument.createElement('style');
    style.textContent = css + `
      .maplibregl-ctrl-bottom-left, .maplibregl-ctrl-bottom-right {
        bottom: var(--map-bottom, 0px);
      }`;
    const container = element.ownerDocument.createElement('div');
    container.style.height = '100%';
    root.append(style, container);
    try {
      this.map = new maplibre.Map({ container, ...(this.style && { minZoom: 0, maxZoom: 22 }) });
      this.echoes = [];
      if (this.style) this.map.on('moveend', () => {
        const { lng, lat } = this.map.getCenter().wrap();
        const zoom = this.map.getZoom();
        const center = [lng, lat];
        if (!this.applying && (!same(this.center, center) || this.zoom !== zoom)) {
          const now = performance.now();
          this.echoes = this.echoes.filter(move => now - move.at < 1000);
          this.echoes.push({ center, zoom, at: now });
        }
        const bounds = this.map.getBounds();
        const west = bounds.getWest(), east = bounds.getEast();
        const wrap = x => x - 360 * Math.floor((x + 180) / 360);
        const full = east - west >= 360;
        events.emit('onregionchange', {
          center: { latitude: lat, longitude: lng }, zoom,
          bounds: { north: bounds.getNorth(), south: bounds.getSouth(),
            west: full ? -180 : wrap(west), east: full || wrap(east) === -180 ? 180 : wrap(east) },
        });
      });
      this.map.on('error', () => {
        if (this.styleState !== 'loading') return;
        this.styleState = 'failed';
        events.emit('unavailable', 'Check the map style URL and access to its resources');
      });
      /*layers*/
      this.map.on('render', this.separate);
      /*layers*/
      this.map.on('style.load', () => {
        this.styleState = 'ready';
        this.draw?.();
      });
      this.setProps(props);
    } catch (error) {
      this.destroy();
      throw error;
    }
  }

  setProps(props) {
    const { styleUrl = this.style, center, zoom, zoomLevel = Math.min(22, Math.max(0, zoom)) } = props;
    const padding = props.cameraPaddingBottom ?? 0;
    let next, pins, overlays;
    try {
      if (!styleUrl.trim()) throw Error('Set styleUrl to a MapLibre style URL');
      if (zoomLevel < -2 || zoomLevel > 22) throw Error('Set zoomLevel between -2 and 22');
      if (!Number.isFinite(padding) || padding < 0) {
        throw Error('Set cameraPaddingBottom to a nonnegative distance in CSS pixels');
      }
      next = position(center);
      /*layers*/
      const { polygons = [], polylines = [], markers = [] } = props;
      pins = keyed(markers.map(item => ({ ...item, point: position(item.coordinate), src: this.picture(item.image) })));
      if (markers.some(({ collisionPriority: p = 0 }) => !(p >= 0 && p <= 999))) {
        throw Error('Use a collisionPriority from 0 to 999');
      }
      const ordered = [...polygons, ...polylines].sort((a, b) => a.zIndex - b.zIndex);
      overlays = keyed(ordered.map(overlay));
      /*layers*/
    } catch (error) {
      // Throwing retires the view. Only the first mount has no valid map to keep.
      if (!this.styleUrl) throw error;
      this.events.emit('unavailable', error.message);
      return;
    }
    if (this.styleUrl !== styleUrl) {
      this.map.setStyle(styleUrl, { diff: false });
      this.styleUrl = styleUrl;
      this.styleState = 'loading';
      /*layers*/
      this.drawn = new Map();
      /*layers*/
    }
    const camera = {};
    this.setCamera(camera, next, zoomLevel);
    if (padding !== (this.padding ?? 0)) {
      this.padding = padding;
      if (padding && !this.edge) this.watchEdge();
      if (!padding) this.stopWatching();
      this.pad(camera);
    }
    this.applyCamera(camera);
    /*layers*/
    this.overlays = overlays;
    if (this.styleState === 'ready') this.draw();
    this.setMarkers(pins);
    /*layers*/
  }

  setCamera(camera, center, zoom) {
    const pan = !same(this.center, center);
    const scale = this.zoom !== zoom;
    if (!pan && !scale) return;
    const settled = this.center && !this.map.isMoving();
    this.center = center;
    this.zoom = zoom;

    // Only a superseded gesture can send a stale answer. A new request
    // during a drag must use the live camera, even before the next moveend.
    const echo = this.echoes.findIndex(move => same(move.center, center) && move.zoom === zoom
      && performance.now() - move.at < 1000);
    if (echo >= 0) {
      this.echoes.splice(0, echo + 1);
      if (this.echoes.length) return;
    } else this.echoes.length = 0;

    if (pan && (!settled || !same(this.map.getCenter().wrap().toArray(), center))) camera.center = center;
    if (scale && (!settled || this.map.getZoom() !== zoom)) camera.zoom = zoom;
  }

  applyCamera(camera) {
    if (!Object.keys(camera).length) return;
    this.applying = true;
    try {
      this.map.jumpTo(camera);
    } finally {
      this.applying = false;
    }
  }

  get safeBottom() {
    // The observed strip includes one extra pixel for fractional window edges.
    return Math.max(0, (this.edge?.offsetHeight ?? 0) - 1);
  }

  pad(camera) {
    const { bottom, height } = this.host.getBoundingClientRect();
    const gap = this.host.ownerDocument.defaultView.innerHeight - bottom;
    const overlap = gap <= -1 ? 0 : Math.max(0, this.safeBottom - Math.max(0, gap));
    const inset = Math.min(this.padding + overlap, Math.max(0, height - 1));
    if (inset === this.inset) return;
    this.inset = inset;
    this.host.style.setProperty('--map-bottom', inset + 'px');
    camera.padding = { bottom: inset };
  }

  watchEdge() {
    const edge = this.edge = this.host.ownerDocument.createElement('div');
    edge.style.cssText = 'position:absolute;bottom:0;width:100%;height:calc(env(safe-area-inset-bottom,0px) + 1px);visibility:hidden';
    this.host.shadowRoot.append(edge);
    const refresh = () => {
      if (this.edge !== edge) return;
      const camera = {};
      this.pad(camera);
      this.applyCamera(camera);
    };
    let previous = 0;
    this.resize = new ResizeObserver(() => {
      if (this.edge !== edge) return;
      refresh();
      const safe = this.safeBottom;
      // Look past clipping parents by one map height. scrollMargin also
      // expands the window, so pull its bottom back to the safe edge.
      const reach = 'scrollMargin' in IntersectionObserver.prototype ? this.host.offsetHeight : 0;
      const rootMargin = safe && `${reach}px 0px -${safe + reach}px`;
      if (rootMargin === previous) return;
      previous = rootMargin;
      this.listeners?.abort();
      this.moves?.disconnect();
      if (safe) {
        // A clipped strip can stay outside the observer during a scroll or resize.
        const viewport = edge.ownerDocument.defaultView;
        this.listeners = new AbortController();
        const { signal } = this.listeners;
        viewport.addEventListener('scroll', refresh, { capture: true, signal });
        viewport.addEventListener('resize', refresh, { signal });
        // A sibling can move the map without resizing it. Observe the first
        // fraction of a pixel past the window boundary and each pixel inside.
        const height = safe + 1;
        this.moves = new IntersectionObserver(refresh, {
          rootMargin, scrollMargin: `0px 0px ${reach}px`,
          threshold: [Number.EPSILON, ...Array.from({ length: height }, (_, i) => (i + 1) / height)],
        });
        this.moves.observe(edge);
      }
    });
    this.resize.observe(edge);
    this.resize.observe(this.host);
  }

  stopWatching() {
    this.listeners?.abort();
    this.moves?.disconnect();
    this.resize?.disconnect();
    this.edge?.remove();
    this.edge = this.moves = this.resize = this.listeners = null;
  }

  /*layers*/
  // Hide a marker that one with a higher priority covers, as MapKit does.
  separate = () => {
    const pins = [...this.markers.values()].sort((a, b) => b.priority - a.priority || 0);
    const ranked = pins.at(-1)?.priority < Infinity;
    if (!ranked && !this.ranked) return;
    this.ranked = ranked;
    const boxes = pins.map(pin => pin.getElement().getBoundingClientRect());
    const kept = [];
    pins.forEach((pin, i) => {
      const { left, right, top, bottom } = boxes[i];
      const covered = pin.priority < Infinity
        && kept.some(b => left < b.right && b.left < right && top < b.bottom && b.top < bottom);
      if (!covered) kept.push(boxes[i]);
      const visibility = covered ? 'hidden' : '';
      const { style } = pin.getElement();
      if (style.visibility !== visibility) style.visibility = visibility;
      if (covered) pin.getElement().blur();
    });
  };

  picture(image) {
    if (image == null) return;
    if (!Object.hasOwn(this.images, image)) {
      throw Error(`Add ${image} to the app and write its path in the source. On the web a marker image is a file under assets/`);
    }
    return this.images[image];
  }

  setMarkers(pins) {
    for (const [id, pin] of this.markers) {
      if (!pins.has(id)) {
        pin.getElement().onclick = null;
        pin.remove();
        this.markers.delete(id);
      }
    }
    for (const [id, { point, label, title, image, src, anchor, offsetX, offsetY, collisionPriority }] of pins) {
      const offset = [offsetX ?? 0, offsetY ?? 0];
      let pin = this.markers.get(id);
      if (!pin) {
        const button = this.host.ownerDocument.createElement('button');
        button.type = 'button';
        button.onclick = () => this.events.emit('markerpress', id);
        pin = new maplibre.Marker({ element: button }).setLngLat(point).addTo(this.map);
        this.markers.set(id, pin);
      } else if (!same(pin.getLngLat().toArray(), point)) pin.setLngLat(point);
      if (!same(pin.offset, offset)) pin.setOffset(pin.offset = offset);
      pin.priority = collisionPriority ?? Infinity;
      const button = pin.getElement();
      const text = label.trim() || id;
      const picture = button.querySelector('img');
      // MapLibre centers the button on the place and cannot change that later.
      button.style.translate = src && anchor === 'bottom' ? '0 -50%' : '';
      if (src) {
        const shown = picture ?? this.host.ownerDocument.createElement('img');
        const scale = /@([23])x\.\w+$/.exec(image)?.[1] ?? 1;
        shown.alt = '';
        shown.onload = this.separate;
        shown.style.cssText = 'display:block;zoom:' + 1 / scale;
        if (shown.getAttribute('src') !== src) shown.src = src;
        if (!picture) {
          button.replaceChildren(shown);
          button.style.cssText += ';border:0;padding:0;background:none';
        }
      } else if (picture || button.textContent !== text) {
        button.textContent = text;
        for (const name of ['border', 'padding', 'background']) button.style[name] = '';
      }
      const name = title?.trim() || text;
      if (button.getAttribute('aria-label') !== name) button.setAttribute('aria-label', name);
    }
    this.separate();
  }

  draw() {
    const map = this.map;
    for (const [id, old] of this.drawn) {
      if (this.overlays.has(id)) continue;
      for (const layer of old.layers) map.removeLayer(layer.id);
      map.removeSource(id);
      this.drawn.delete(id);
    }
    // New layers go on top. Once the orders diverge, append the remaining
    // retained layers in paint order too, keeping each fill under its stroke.
    const order = this.drawn.keys();
    let reorder = false;
    for (const [id, { data, layers, points }] of this.overlays) {
      const old = this.drawn.get(id);
      reorder ||= order.next().value !== id;
      if (!old) {
        map.addSource(id, { type: 'geojson', data });
        for (const layer of layers) map.addLayer(layer);
      } else {
        if (points.length !== old.points.length || points.some((p, i) => !same(p, old.points[i]))) {
          map.getSource(id).setData(data);
        }
        for (const [index, layer] of layers.entries()) {
          for (const [key, value] of Object.entries(layer.paint)) {
            if (value !== old.layers[index].paint[key]) map.setPaintProperty(layer.id, key, value);
          }
        }
        if (reorder) for (const layer of layers) map.moveLayer(layer.id);
      }
    }
    this.drawn = this.overlays;
  }

  /*layers*/
  destroy() {
    this.stopWatching();
    /*layers*/
    this.setMarkers(new Map());
    /*layers*/
    this.map?.remove();
    this.host.remove();
  }
}

export const implementation = ({ config }) => config;
export const roster = { 'map-view': { view: MapView }, Map: { view: MapView } };

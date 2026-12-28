const blue = '#0a7aff';
const point = ['==', ['geometry-type'], 'Point'];
const placed = { 'icon-allow-overlap': true, 'icon-ignore-placement': true };
const source = 'exact-people';
const PEOPLE = [
  { type: 'fill', filter: ['!', point], paint: { 'fill-color': blue, 'fill-opacity': 0.15 } },
  { type: 'symbol', filter: ['has', 'heading'],
    layout: { ...placed, 'icon-image': 'exact-heading', 'icon-rotate': ['get', 'heading'], 'icon-rotation-alignment': 'map' } },
  { type: 'circle', filter: point,
    paint: { 'circle-radius': 7, 'circle-color': blue, 'circle-stroke-width': 3, 'circle-stroke-color': '#ffffff' } },
];

function person({ center, accuracy, heading }) {
  const at = position(center);
  if (!Number.isFinite(accuracy ?? 0) || accuracy < 0) throw Error('Set accuracy to a nonnegative distance in meters');
  if (heading != null && !(heading >= 0 && heading <= 360)) throw Error('Set heading between 0 and 360 degrees');
  const feature = (type, coordinates, properties = {}) => ({ type: 'Feature', properties, geometry: { type, coordinates } });
  const dot = feature('Point', at, heading == null ? {} : { heading });
  if (!accuracy) return [dot];
  // The points at this distance on a sphere of the Earth's mean radius.
  const rad = Math.PI / 180, far = accuracy / 6371008.8, north = at[1] * rad;
  // At the antipodal distance the entire world is within the reported accuracy.
  if (far >= Math.PI) {
    const world = [[-180, -90], [180, -90], [180, 90], [-180, 90], [-180, -90]];
    return [feature('Polygon', [world]), dot];
  }
  // Rotate a circle on the unit sphere. atan2 stays defined at either pole.
  const pole = north < 0 ? -1 : 1;
  const ring = Array.from({ length: 64 }, (_, i) => {
    const turn = i * Math.PI / 32;
    const toward = pole * Math.sin(far) * Math.cos(turn);
    const x = Math.cos(north) * Math.cos(far) - Math.sin(north) * toward;
    const y = Math.sin(far) * Math.sin(turn);
    const z = Math.sin(north) * Math.cos(far) + Math.cos(north) * toward;
    return [at[0] + Math.atan2(y, x) / rad, Math.atan2(z, Math.hypot(x, y)) / rad];
  });
  // A circle around a pole closes along the edge of the world.
  if (Math.abs(north) + far >= Math.PI / 2) {
    ring[0][0] = at[0] + 180;
    ring.push([at[0] - 180, ring[0][1]], [at[0] - 180, pole * 90], [at[0] + 180, pole * 90]);
  }
  ring.push(ring[0]);
  return [feature('Polygon', [ring]), dot];
}

function cone(document, ratio) {
  const radius = 36;
  const canvas = document.createElement('canvas');
  canvas.width = canvas.height = Math.ceil(2 * radius * ratio);
  const draw = canvas.getContext('2d');
  draw.scale(ratio, ratio);
  draw.translate(radius, radius);
  const fade = draw.createRadialGradient(0, 0, 0, 0, 0, radius);
  fade.addColorStop(0, blue);
  fade.addColorStop(1, blue + '00');
  draw.moveTo(0, 0);
  draw.arc(0, 0, radius, -2 / 3 * Math.PI, -1 / 3 * Math.PI);
  draw.fillStyle = fade;
  draw.fill();
  return draw.getImageData(0, 0, canvas.width, canvas.height);
}

class UserView extends roster.Map.view {
  setProps(props) {
    try {
      const users = props.users ?? [];
      const key = JSON.stringify(users);
      this.nextPeople = key === this.people?.key ? this.people :
        { key, data: { type: 'FeatureCollection', features: users.flatMap(person) } };
    } catch (error) {
      if (!this.styleUrl) throw error;
      this.events.emit('unavailable', error.message);
      return;
    }
    super.setProps(props);
  }

  // Only an accepted update reaches the camera.
  setCamera(...camera) {
    this.people = this.nextPeople;
    super.setCamera(...camera);
  }

  draw() {
    const { map, people } = this;
    const live = map.getSource(source);
    super.draw(live ? PEOPLE.length : 0);
    if (!people.data.features.length) {
      if (live) {
        for (const layer of PEOPLE) map.removeLayer(source + layer.type);
        map.removeSource(source);
      }
      return;
    }
    if (!live) {
      map.addSource(source, { type: 'geojson', data: people.data });
      for (const layer of PEOPLE) map.addLayer({ ...layer, id: source + layer.type, source });
    } else {
      if (this.drawnPeople !== people) live.setData(people.data);
      if (map.getLayersOrder().at(-1) !== source + 'circle') {
        for (const layer of PEOPLE) map.moveLayer(source + layer.type);
      }
    }
    if (!map.hasImage('exact-heading') && people.data.features.some(f => 'heading' in f.properties)) {
      const pixelRatio = devicePixelRatio;
      map.addImage('exact-heading', cone(this.host.ownerDocument, pixelRatio), { pixelRatio });
    }
    this.drawnPeople = people;
  }
}

roster.Map = { view: UserView };

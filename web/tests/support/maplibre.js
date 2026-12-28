// A stand-in for the map library: it keeps layers, sources and markers and draws no tiles.
export default {
  Map: class {
    layers = []
    sources = new Map()
    constructor({container}) {
      this.container = container
      window.metro = this
      container.style.position = 'relative'
      this.corners = ['left', 'right'].map(side => {
        const corner = document.createElement('div')
        corner.className = 'maplibregl-ctrl-bottom-' + side
        corner.style.position = 'absolute'
        container.append(corner)
        return corner
      })
    }
    on(event, handler) { this[event] = handler }
    setStyle(url) {
      this.style = url
      if (url === '/style.json') queueMicrotask(this['style.load'])
    }
    jumpTo({padding, ...camera}) {
      if (padding) this.padding = padding.bottom
      if (Object.keys(camera).length) this.camera = {...this.camera, ...camera}
    }
    getCenter() {
      const [lng, lat] = this.camera?.center ?? [0, 0]
      return {wrap: () => ({lat, lng, toArray: () => [lng, lat]})}
    }
    getZoom() { return this.camera?.zoom ?? 0 }
    isMoving() { return !!this.dragging }
    getBounds() { return {getWest: () => -122.5, getEast: () => -122.3, getNorth: () => 38, getSouth: () => 37} }
    addSource(id, {data, cluster}) {
      this.sources.set(id, {data, cluster, geometry: data.geometry, writes: 0,
        setData(next) { this.data = next; this.geometry = next.geometry; this.writes++ },
        getClusterExpansionZoom: async id => id})
    }
    getSource(id) {
      if (!this.style) throw TypeError('the map has no style')
      return this.sources.get(id)
    }
    removeSource(id) { this.sources.delete(id) }
    addLayer(layer) { this.layers.push(layer) }
    removeLayer(id) { this.layers = this.layers.filter(layer => layer.id !== id) }
    moveLayer(id) { this.layers.push(...this.layers.splice(this.layers.findIndex(l => l.id === id), 1)) }
    setPaintProperty(id, key, value) { this.layers.find(l => l.id === id).paint[key] = value }
    setLayoutProperty(id, key, value) { this.layers.find(l => l.id === id).layout[key] = value }
    getLayer(id) { return this.layers.find(l => l.id === id) }
    getLayersOrder() { return this.layers.map(l => l.id) }
    getCanvas() { return this.canvas ??= document.createElement('canvas') }
    hasImage(id) { return !!this.images?.[id] }
    addImage(id, image, {pixelRatio}) { (this.images ??= {})[id] = image.width / pixelRatio }
    // One degree is 100 pixels here.
    project([lng, lat]) { return {x: lng * 100, y: lat * 100} }
    queryRenderedFeatures([[left, top], [right, bottom]], {layers}) {
      return (this.rendered ?? []).filter(({source, geometry: {coordinates: [lng, lat]}}) => layers.includes(source)
        && lng * 100 >= left && lng * 100 <= right && lat * 100 >= top && lat * 100 <= bottom)
    }
    easeTo(camera) { this.jumpTo(camera); this.moveend() }
    remove() { this.container.remove() }
  },
  Marker: class {
    constructor({element}) { this.button = element }
    getElement() { return this.button }
    getLngLat() { return {toArray: () => this.point} }
    setLngLat(point) { this.point = point; return this }
    setOffset([x, y]) { this.button.style.cssText += ';position:absolute;left:' + x + 'px;top:' + y + 'px' }
    addTo(map) { map.container.append(this.button); map.pin = this.button; return this }
    remove() { this.button.remove() }
  },
}

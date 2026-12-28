package org.maplibre.android.style.sources

import org.maplibre.geojson.Feature
import org.maplibre.geojson.FeatureCollection
import org.maplibre.geojson.Geometry

abstract class Source(val id: String)

class GeoJsonOptions {
    var cluster = false
    fun withCluster(on: Boolean) = apply { cluster = on }
    fun withClusterRadius(radius: Int) = this
}

class GeoJsonSource private constructor(id: String) : Source(id) {
    lateinit var geometry: Geometry
    var features = emptyList<Feature>()
    var options = GeoJsonOptions()
    var writes = 0

    constructor(id: String, geometry: Geometry) : this(id) { this.geometry = geometry }
    constructor(id: String, points: FeatureCollection, options: GeoJsonOptions) : this(id) {
        features = points.features()!!
        this.options = options
    }

    fun setGeoJson(geometry: Geometry) { this.geometry = geometry; writes++ }
    fun setGeoJson(points: FeatureCollection) { features = points.features()!!; writes++ }
    fun getClusterExpansionZoom(cluster: Feature) = cluster.getNumberProperty("cluster_id").toInt()
}

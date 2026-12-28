package org.maplibre.android.style.layers

import org.maplibre.android.style.expressions.Expression

abstract class Layer(val id: String, val sourceId: String) {
    /** A style that goes away keeps its layers. */
    var added = false
    val properties = mutableMapOf<String, Any?>()
    fun setProperties(vararg values: PropertyValue<*>) = values.forEach { properties[it.name] = it.value }
}

class LineLayer(id: String, source: String) : Layer(id, source)

abstract class FilteredLayer(id: String, source: String) : Layer(id, source) {
    var shows: Expression? = null
    fun setFilter(filter: Expression) { shows = filter }
}

class FillLayer(id: String, source: String) : FilteredLayer(id, source)

class CircleLayer(id: String, source: String) : FilteredLayer(id, source)

class SymbolLayer(id: String, source: String) : FilteredLayer(id, source)

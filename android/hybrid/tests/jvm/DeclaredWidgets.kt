package exact.android

/** The build writes these from app.json. */
internal val widgetFiles = listOf<Triple<String, String, List<String>>>(
    Triple("a.values", "next\u0000trains", listOf("exact.android.ExactWidget_61")),
    Triple("country.rows", "countries", listOf("exact.android.ExactWidget_61")),
    Triple("city.rows", "cities", listOf("exact.android.ExactWidget_61")),
)

internal const val WIDGET_CHOICES = true

internal const val WIDGET_PINS = true

internal val listedWidgets = listOf("a" to "61")

internal val widgetConfigurations = mapOf<String, WidgetConfiguration>(
    "exact.android.ExactWidget_61" to WidgetConfiguration("a", "Forecast", listOf(
        WidgetParameter("land", "Country", entity = "country", row = "Country"),
        WidgetParameter("city", "City", entity = "city", row = "City", within = "land"),
        WidgetParameter("unit", "Unit", listOf(WidgetRow("c", "Celsius"), WidgetRow("f", "Fahrenheit")), "c"),
    )),
)

internal val placedWidgets = listOf<String>("exact.android.ExactWidget_61")

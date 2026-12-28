package exact.android

private val state = arrayOf("place", "status", "done", "short", "eta")

internal val liveUpdates = listOf(
    LiveUpdate(
        "delivery", "DeliveryState", LiveChannel("deliveries", "Deliveries", 3, "exact_sound_1"), "Delivery",
        state[0], state[1], state[2], state[3], state[4], false, listOf("/orders/" to false, "order" to true),
    ),
    LiveUpdate(
        "plain", "Plain", LiveChannel("exact.activity.plain", null, 2), null,
        null, null, null, null, null, true, listOf(),
    ),
)

internal fun liveUpdateIcon(context: android.content.Context): Int = 7

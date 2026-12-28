package exact.modules.exact_media

import exact.android.ExactModuleContext
import exact.android.ExactPlaybackLevels

/** The activity plays the app's sounds, so it also measures them. */
internal suspend fun playbackLevel(context: ExactModuleContext, id: String, emit: suspend (Double) -> Unit) =
    (context.androidContext as ExactPlaybackLevels).playbackLevel(context, id, emit)

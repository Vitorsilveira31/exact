# LLP 1042: Video: browser semantics, native playback

**Type:** Spec
**Status:** Stub; public text pending

`video` is a replaced leaf element with the browser's semantics. On the web it is an `HTMLVideoElement`; on Apple hosts AVFoundation's player and its views do the decoding, controls and presentation.

`video` and `audio` can hold HTML's `source` elements instead of a `src`. A browser plays the first file that it can, by `type`. A transparent video needs this, because no file format is transparent in every browser. An app plays one address, so the compiler gives it the first file whose `type` its platform can play. Linux and Windows take one `src`.

Android's `MediaPlayer` drops the alpha of VP9 and plays no HEVC with alpha. A `source` with `alpha="stacked"` names an ordinary file for it: the upper half of each frame is the picture, with colours that are not multiplied by their opacity, and the lower half is the mask. One decoded frame holds both, so seeking and speed cannot separate them, and the player keeps its sound and its events. The canvas draws the frame twice at the video's place in the paint order, the second time as a mask, so it needs no OpenGL and works from Android 10. An ordinary video stays a view behind the canvas, whose shape the canvas clears.

A `poster` shows in the video's box, with the video's `object-fit`, until the video first plays or is moved to another time, as HTML's show poster flag says. A paused video that has not played keeps it. On Android the floating window shows the player's frame, while the page keeps its poster until playback or a seek by the person or the app. The host also waits for the player's first frame, and shows the poster again while a player that was off screen starts over. In the scene a poster is the `ImageSource` and `ImageStyle` of the video's node, so it loads and is cached as an `image` is. A poster that fails sends no `error`, and the video shows without it. On Android the canvas draws it at the video's place in the paint order and clears the shape for the player's view only when the film shows. The controls draw over the poster inside the same rounded clip, below later page content. The native controls keep touch and accessibility. iOS and macOS refuse `poster` until they draw it.

On the web and in standalone iOS, macOS and Android apps, `startTime` and `endTime` select a part of a video in seconds. The end is exclusive. A playing video takes a new part at the next boundary unless a seek into it starts it sooner. When the parts touch, the Apple player extends the end of the same item and reports the boundary without seeking. A repeat stays inside the part and sends no `ended` until it gives way to another part or stops at the end. The Android player has no end to set and reports none of its frames. For a stop, jump or repeat, the host schedules a pause up to 100 ms before the end, capped at half the part. This allows for queued frames and for the main thread to dispatch the pause. The last frames can be cut short and a late callback can overshoot. Playback starts only when the seek arrives. Parts that touch play on without a pause. `VideoPlaybackTest` checks the calls to the player and the events. The Apple tests `a_video_plays_one_part_of_its_file_and_then_the_next` read the numbers in decoded frames and count events.

On Android an empty part or a start at or past the file end selects the whole file. A development build warns once per video. Removing both bounds restores the player's own loop.

On Android, Play after moving a paused `audio` or `video` to its end waits for the player to return to the start. A seek during that return wins. An `audio` that opens for playback with its first position at the end also starts at zero.

In standalone iOS apps an `audio` takes the same times in seconds. A new range replaces the playing range immediately. Seeks stay within it, Play after completion starts it again and a loop repeats it. Without a loop the player stops at the exclusive end and sends one `ended`. Omitting both times restores the whole file.

Its public text has not been written. Cite it by number, and do not rely on content it does not yet have.

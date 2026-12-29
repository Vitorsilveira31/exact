# Recipe: a step sequencer

For a count-in or a short backing pattern on standalone iOS, macOS, Android
and web, run `exact module install audio`. Use the
[practice example](../../../../modules/AUTHORING.md#schedule-short-sounds)
to place all the cues on one clock. The app supplies the samples and
converts beats to millisecond offsets.

To play pads or drums as someone presses them, declare each WAV file with
`sound` and call [`playSound`](../../../../docs/site/pages/contract-grammar.md#theme-font-sound-and-other-resources).
It runs on the web, macOS, and standalone iOS and Android. No host runs the
built-in `sequence`, `exactTransport()` or `exactMIDI()`.

A syntax rewrite can succeed and `exact check app.contract` can pass even
when the app cannot run. Check a copy with `exact check web`, `exact check ios`
or `exact check android` for each platform you ship.

To score notes against the take, [read a MIDI keyboard](../../../../modules/AUTHORING.md#read-notes-from-a-midi-keyboard)
on the same clock. To score a voice or an acoustic instrument on standalone iOS, macOS, Android
and the web, [hear the microphone](../../../../modules/AUTHORING.md#hear-the-microphone).
For voice notes,
[`@exact/media`](../../../../modules/PACKAGES.md#exactmedia) can return a
finished recording on the web and standalone iOS, Android and macOS.

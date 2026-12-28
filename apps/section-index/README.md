# Jump by reading on iOS

Copy `modules/section-index` into the app's `modules` directory and add
`"local/section-index"` to `packages` in `app.json`. Only apps that select
the module build its UIKit control.

[Words](app.contract) keeps its words in reading order. After filtering,
the first word in each group supplies a short label and a stable row key.
The control sends that key on touch or VoiceOver adjustment. Keep labels
unique and give each entry room for one character. To preserve a route's
collapsing title, overlay the control at the trailing edge instead of
wrapping the route's list in a row.

An empty key draws a magnifier. Its label names the destination for
VoiceOver. Words maps it to the first row, the search field, even when
Archived comes next. Omit this entry for a list without search.

Run `exact test` here for the virtualized jumps. To check dragging and
accessibility adjustment on a booted arm64 simulator, set `UDID` to its
identifier and run the following commands.

```sh
xcrun --sdk iphonesimulator swiftc -target arm64-apple-ios17.0-simulator \
  modules/section-index/ios/IndexControl.swift tests/Adjustment.swift -o "$PWD/adjust"
xcrun simctl spawn "$UDID" "$PWD/adjust"
```

# LLP 1066: Gradients: CSS `background-image`, one layer, every host

**Type:** RFC
**Status:** Stub; public text pending

The kernel carries CSS `background-image` as text in one row. Chrome is the oracle. The web, UIKit and AppKit paint up to four linear, radial, conic or repeating linear gradients. The Android canvas paints up to four linear or radial gradients with percentage stops. Each host measures the gradients in the padding box.

A native ramp holds up to 16 expanded stops with fixed or `light-dark()` colours. Apple hosts admit pixel stops within 16,777,216 px of the start. A size transition moves those stops only while the declaration stays the same. Apps with a single linear gradient and percentage stops omit the extra scene fields and their reader.

Its public text has not been written. Cite it by number, and do not rely on content it does not yet have.

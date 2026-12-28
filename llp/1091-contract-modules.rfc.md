# LLP 1091: Contract modules

**Type:** RFC
**Status:** Stub; public text pending

It gives each Contract file its own scope: `use X from "./f.contract"` brings in only the names imported, so two files may declare the same name without colliding.

`use X from "./f.contract" by platform` selects `f.<target>.contract` beside `f.contract` when it exists, and `f.contract` otherwise. Only the selected file and its imports join the program. `f.contract` is always required, because it is the interface that every selected file is checked against: each name of the line, with a component's props, callbacks and slots, a style's or `fn`'s parameters, a `fn`'s result, a type's fields and an enum's values. An error in a selected file never falls back, so a broken override cannot ship the shared component unnoticed.

`packages` in `app.json` is one list for every target. A package is unused (`manifest-package-unused`) only if the files of no target use it. When the checked target does not use a listed package, the check loads the sources that each other target selects, without lowering them. If those sources do not load, the check does not call the package unused, and the check of that target reports the error. A target refuses, links and asks permission for only the packages that its own files use.

A session reads the file its host selects: inspection names that file and line, and a live style edit changes it. The portable preview has no target and reads `f.contract`.

Its public text has not been written. Cite it by number, and do not rely on content it does not yet have.

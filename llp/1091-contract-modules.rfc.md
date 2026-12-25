# LLP 1091: Contract modules

**Type:** RFC
**Status:** Stub; public text pending

It gives each Contract file its own scope: `use X from "./f.contract"` brings in only the names imported, so two files may declare the same name without colliding.

`use X from "./f.contract" by platform` selects `f.<target>.contract` beside `f.contract` when it exists, and `f.contract` otherwise. Only the selected file and its imports join the program. `f.contract` is always required, because its components are the interface that every selected file is checked against. An error in a selected file never falls back, so a broken override cannot ship the shared component unnoticed.

Its public text has not been written. Cite it by number, and do not rely on content it does not yet have.

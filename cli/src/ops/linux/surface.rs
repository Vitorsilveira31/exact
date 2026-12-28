//! The library of an app whose own Rust types draw its canvases (LLP 1231.000 D11).
use super::*;
pub(super) use stage::Surfaces as Library;

/// The app's rows, after a check that each canvas has one.
pub(super) fn library(
    map: &contract::SourceMap,
    plan: &exact_plan::Plan,
    app: &api::App,
) -> Result<Option<Library>, String> {
    app.surfaces
        .as_ref()
        .map(|_| Library::new(map, plan))
        .transpose()
}

impl Library {
    /// Builds the library, puts it in `product` and answers the sources that it was built from.
    pub(super) fn build(
        &self,
        root: &Path,
        product: &Path,
        app: &mut api::App,
    ) -> Result<BTreeSet<PathBuf>, String> {
        let sdk = exact_apple_tool::root();
        let out = root.join("target/exact-linux/surface");
        let file = product.join(api::surfaces::FILE);
        let read = self.write(&sdk, root, &out, &file)?;
        if let Some(surfaces) = &mut app.surfaces {
            surfaces.seal(&file)?;
        }
        Ok(read)
    }
}

//! What one build does with its product.
use super::*;

pub(super) enum BuildAction<'a> {
    Compile,
    Link,
    LinkWithLaunchAudit(&'a Path),
    /// Link the product with a session archive of its own (LLP 1190 C8).
    LinkOwn(core_product::Own),
    LinkPath {
        core: bool,
        out: Option<&'a Path>,
    },
    LinkSimulatorApp,
    /// Whether it is for this machine alone, after the directory that takes it.
    ModuleHost(&'a Path, bool),
    /// Link that product again, with the host's launch mark compiled in.
    LinkObserved(core_product::Own),
    LinkOrigin,
    LinkOriginProbe(origin_product::Probe<'a>),
    #[cfg(test)]
    OriginLinkSeed {
        origin: bool,
        out: &'a Path,
        edit: &'a origin_product_tests::LinkEdit<'a>,
    },
    /// Report the Swift that a build would compile, and stop there.
    #[cfg(test)]
    ListSwift(&'a BuildAction<'a>, &'a mut prebuilt_reader_tests::Linked),
    LinkImageFieldProbe,
    LinkScrollOnlyAutomationSeed,
    RecordSwift {
        selection: &'a mut String,
        archive: Option<&'a Path>,
    },
    PrepareAndLink(fn(bool) -> Result<PathBuf>),
}

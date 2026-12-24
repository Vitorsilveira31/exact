//! What a native target cannot do, refused at each place that the source writes it.

use super::SourceMap;
use crate::CompileError;

impl SourceMap {
    pub(crate) fn check_host_support(&self, target: &str) -> Result<(), Vec<CompileError>> {
        let sites = self.unpruned().map_or(&self.sites, |(_, map)| &map.sites);
        if target == "web" {
            return Ok(());
        }
        let mut errors = Vec::new();
        let mut refuse = |id, span, message| {
            errors.push(
                self.sources
                    .resolve(contract_lower::LowerError { id, message, span }.into()),
            );
        };
        if matches!(target, "ios" | "macos") {
            for &span in &sites.share_paths {
                refuse("share-file-target", span, format!(
                    "`{target}` cannot share files yet. `exactPage().canShareFiles` is false even with `fs.read`. \
                     Share text with `text=` or a picture with `files=[\"#id\"]`."
                ));
            }
        }
        if target == "android" {
            for &span in &sites.share_files {
                let message = "`android` cannot share pictures or files yet. \
                               Share text with `text=` or a link with `url=`.";
                refuse("share-file-target", span, message.to_owned());
            }
        }
        for &span in &sites.frame_sizing {
            refuse("lower-attr-tag", span,
                format!("`{target}` does not support `frame-sizing`. Omit `frame-sizing` or target web."));
        }
        if let Some(span) = sites.backdrop {
            refuse(
                "lower-attr-tag",
                span,
                format!(
                    "`{target}` cannot paint a dialog's `::backdrop`. Omit the part or target web."
                ),
            );
        }
        if let Some(span) = sites.mouse_detail.filter(|_| target != "macos") {
            refuse("mouse-detail-target", span,
                format!("`{target}` cannot distinguish clicks from keyboard or assistive presses. Omit `MouseEvent.detail` or target web or macOS."));
        }
        if errors.is_empty() {
            Ok(())
        } else {
            Err(errors)
        }
    }
}

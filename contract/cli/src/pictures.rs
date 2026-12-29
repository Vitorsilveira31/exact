//! A source that answers an `Image` (LLP 1162.003).
use crate::{CompileError, SourceMap};
use contract_syntax::Span;
use exact_plan::{Plan, ResourcesId};

/// One refusal for each resource that reads such a source on another host.
pub(crate) fn refusals(plan: &Plan, target: &str, map: Option<&SourceMap>) -> Vec<CompileError> {
    if matches!(
        target,
        "web" | "ios" | "macos" | "android" | "linux" | "windows"
    ) {
        return Vec::new();
    }
    let mut errors = Vec::new();
    for (index, row) in plan.resources.iter().enumerate() {
        let source = plan.str(row.source);
        if !(plan.fetch_named(source)).is_some_and(|f| plan.answers_picture(f)) {
            continue;
        }
        let site = map.and_then(|m| m.resource_source(ResourcesId(index as u32)));
        let mut error = CompileError::from(contract_lower::LowerError {
            id: "source-image-target",
            message: format!("`{target}` cannot show the picture that `{source}` answers. The web, iOS, macOS, Android, Linux and Windows take `-> Image`."),
            span: site.map_or_else(Span::default, |(_, span)| span),
        });
        error.file = site.map(|(file, _)| file.into());
        errors.push(error);
    }
    errors
}

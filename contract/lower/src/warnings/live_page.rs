//! `lower-live-page`: a `live` source read in a page of a route or in a row of a list. The
//! native hosts ask such a read once; the web keeps it up to date (LLP 1016.004 D1).

use super::launch::authored;
use crate::LowerError;
use contract_types::Checked;

pub(super) fn check(checked: &Checked<'_>, out: &mut Vec<LowerError>) {
    let resources = checked.expanded.root.resources.iter();
    for r in resources.filter(|r| r.each.is_some()) {
        let source = checked.file.sources.iter().find(|s| s.name == r.source);
        if source.is_some_and(|s| s.lines.iter().any(|line| line.key == "live")) {
            out.push(LowerError {
                id: "lower-live-page",
                message: format!(
                    "`{}` is `live`, but in a route's page or a list's row the native apps ask for it once and do not see later changes. Declare it in the root component and pass its value here, or `refresh` it",
                    authored(&r.name)
                ),
                span: r.span,
            });
        }
    }
}

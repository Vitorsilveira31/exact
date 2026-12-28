//! A hostless test answers the prompt for the operations it imported.
use exact_plan::Plan;

/// Only the declared operations use this permission. An app-owned operation with the same
/// spelling must still provide its own reply.
pub struct Permission {
    /// The source of each call, and whether it fails without the permission.
    pub calls: Vec<(String, bool)>,
    pub name: &'static str,
    pub denial: &'static str,
}

pub fn permission(plan: &Plan) -> Option<Permission> {
    let rows = plan
        .modules
        .iter()
        .filter(|row| super::provider_interface(plan.str(row.package)) == "@exact/notifications");
    let calls: Vec<_> = rows
        .filter_map(|row| {
            let fails = match plan.str(row.declared) {
                "scheduleLocal" | "setAppBadge" => true,
                "clearAppBadge" => false,
                _ => return None,
            };
            Some((plan.str(plan.source(row.source).name).to_owned(), fails))
        })
        .collect();
    (!calls.is_empty()).then_some(Permission {
        calls,
        name: "permission.notifications",
        denial: "PermissionDenied",
    })
}

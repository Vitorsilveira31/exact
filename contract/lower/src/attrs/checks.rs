//! Attributes that cannot stand together on one element.

use crate::{err, values, LowerError};
use contract_syntax::{Attr, Expr};

pub(crate) fn check_owner_clearance(expanded: &[Attr]) -> Result<(), LowerError> {
    if let Some(a) = expanded
        .iter()
        .find(|a| a.name == "-exact-additional-safe-area")
    {
        if expanded.iter().any(|b| {
            matches!(
                b.name.as_str(),
                "navigationBack" | "-exact-safe-area" | "-exact-safe-area-padding"
            ) || (b.name == "role" && matches!(&b.value, Expr::Str(role, _) if role=="tabpanel"))
        }) {
            return err(
                "lower-attr-value",
                "Use additional safe area on a route or descendant without safe-area padding",
                a.span,
            );
        }
    }
    if let Some(a) = expanded
        .iter()
        .find(|a| a.name == "-exact-safe-area-padding")
    {
        if expanded.iter().any(|b| {
            matches!(
                b.name.as_str(),
                "navigationKey" | "navigationBack" | "-exact-safe-area" | "-exact-safe-area-ignore"
            ) || (b.name == "role" && matches!(&b.value, Expr::Str(role, _) if role=="tabpanel"))
        }) {
            return err(
                "lower-attr-value",
                "Reserve space on a descendant box and put the edge opt-out on its child",
                a.span,
            );
        }
    }
    if let Some(a) = expanded
        .iter()
        .find(|a| a.name == "-exact-directional-layout-margins")
    {
        if expanded.iter().any(|b| b.name == "-exact-layout-margins") {
            return err(
                "lower-attr-value",
                "Choose either physical or directional layout margins on a view",
                a.span,
            );
        }
    }
    if let Some(a) = expanded
        .iter()
        .find(|a| a.name == "-exact-safe-area-ignore")
    {
        let (_, aligned) = values::safe_area_ignore(&a.value)?;
        if (aligned && expanded.iter().any(|b| b.name == "navigationKey"))
            || expanded
                .iter()
                .any(|b| matches!(b.name.as_str(), "navigationBack" | "-exact-safe-area"))
        {
            return err(
                "lower-attr-value",
                "Use one safe-area property on a route or descendant. Only descendants can align",
                a.span,
            );
        }
    }
    // @ref LLP 1123 D4 — the opt-out is a content owner's: a route or a
    // tab panel, whose host clears its chrome. On any other box it would
    // turn nothing off.
    if let Some(a) = expanded.iter().find(|a| a.name == "-exact-safe-area") {
        let owner = expanded.iter().any(|b| {
            b.name == "navigationKey"
                || (b.name == "role" && matches!(&b.value, Expr::Str(r, _) if r == "tabpanel"))
        });
        if !owner {
            return err(
                    "lower-attr-value",
                    format!("`{}` turns off a content owner's clearance of its chrome, so it goes on a route (a box with `navigationKey`) or a `tabpanel`; elsewhere pad with `var(--exact-safe-area-inset-*)`", a.name),
                    a.span,
                );
        }
    }
    Ok(())
}

pub(crate) fn check_layout_pan(attrs: &[Attr]) -> Result<(), LowerError> {
    let has = |name| attrs.iter().any(|a| a.name == name);
    if has("pan") && !has("gesture") {
        return Ok(());
    }
    for (name, id) in [
        ("pancancel", "lower-layout-pan-cancel"),
        (crate::dataset::PAN_START, "lower-layout-pan-start"),
    ] {
        if let Some(a) = attrs.iter().find(|a| a.name == name) {
            return err(id, format!("`{name}` needs a layout `pan` handler on the same element. Keep a gesture program on a separate element."), a.span);
        }
    }
    Ok(())
}

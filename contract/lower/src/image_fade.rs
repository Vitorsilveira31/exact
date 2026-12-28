//! What an `image` shows until its picture is ready: `placeholder` and `fadeDuration`.
use crate::{
    err,
    values::{numeric_literal, string_leaves},
    LowerError,
};
use contract_syntax::{Attr, Expr};

pub(crate) fn check(tag: &str, source: Option<&Expr>, attrs: &[Attr]) -> Result<(), LowerError> {
    let named = |name: &str| attrs.iter().find(|a| a.name == name);
    let fade = named("fadeDuration");
    if tag != "image" {
        return match fade {
            Some(a) => err(
                "lower-attr-tag",
                format!("`fadeDuration` belongs to `image`, not `{tag}`. Another element fades with an `opacity` and a `transition`"),
                a.span,
            ),
            None => Ok(()),
        };
    }
    let stand_in = named("placeholder");
    if let Some(a) = fade.filter(|a| !takes(&a.value)) {
        return err(
            "lower-attr-value",
            "`fadeDuration` takes milliseconds, a number of at least 0 without quotes: `fadeDuration=250`",
            a.span,
        );
    }
    if stand_in.is_some_and(|a| symbol(&a.value)) {
        return err(
            "lower-attr-value",
            "`placeholder` takes a picture: a file of the app, an `https:` address or a `data:` address. It cannot be a symbol",
            stand_in.unwrap().span,
        );
    }
    if let Some(a) = stand_in.or(fade).filter(|_| source.is_some_and(symbol)) {
        return err(
            "lower-attr-value",
            format!(
                "a symbol is ready at once, so its `image` takes no `{}`",
                a.name
            ),
            a.span,
        );
    }
    // The web draws both as the image's background.
    match (stand_in.or(fade), named("background-image")) {
        (Some(ours), Some(a)) => err(
            "lower-attr-tag",
            format!("an `image` with a `{}` takes no `background-image`. Put the background on a box around the image", ours.name),
            a.span,
        ),
        _ => Ok(()),
    }
}

/// A computed number below 0 counts as 0 when the page runs.
fn takes(value: &Expr) -> bool {
    match value {
        Expr::Str(..) => false,
        Expr::Ternary(_, yes, no, _) => takes(yes) && takes(no),
        _ => numeric_literal(value).is_none_or(|n| n.is_finite() && n >= 0.),
    }
}

fn symbol(value: &Expr) -> bool {
    let mut texts = Vec::new();
    string_leaves(value, &mut texts);
    texts.iter().any(|(text, _)| text.starts_with("symbol:"))
}

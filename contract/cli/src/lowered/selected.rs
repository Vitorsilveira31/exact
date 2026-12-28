//! The two compiles of a program whose target leaves out arms of `exactPage().platform`
//! conditions (LLP 1258.003 D4).

use super::*;
use contract_syntax::Expr;

/// The program for one target, from a whole program that a language check accepted.
pub(crate) struct CheckedSelection {
    target: Option<String>,
    manifest: Vec<u8>,
    whole: File,
    file: Box<File>,
}

/// Compile a loaded program. When its target leaves out some arms, the whole program is compiled
/// first, for no host: that checks every arm as a check without a host does (LLP 1258.003 D4).
/// `exact check` checks and then admits in one session: its check is the compile for no host, and
/// its admission takes the selected program from it. A target that refuses only the selected
/// program compiles the whole one: a route can name a scroller of an arm that is left out.
/// What only the target warns about comes from the admission then.
#[allow(clippy::too_many_arguments)]
pub(super) fn compile_loaded_lowered_with_holes(
    cx: &mut CompileCx<'_>,
    path: &Path,
    app_root: &Path,
    file: File,
    mut sources: sources::Sources,
    target: Target<'_>,
    mut warned: Option<&mut Vec<CompileError>>,
    holes_out: Option<&mut TypedHoles>,
    refused: &mut sources::Refused,
) -> Result<(LoweredPlan, Option<SourceMap>), Vec<CompileError>> {
    let checked = cx.checked.take();
    let admitting = checked.is_some();
    cx.selected = sources.selected.take();
    if cx.selected.is_none() {
        return compile_loaded_once(
            cx, path, app_root, file, sources, target, warned, holes_out, refused,
        );
    }
    let checking = holes_out.is_some();
    let known = checked.filter(|checked| {
        !checking
            && checked.target == cx.page_target
            && checked.manifest == sources.manifest_bytes
            && checked.whole == file
    });
    let selected = if let Some(known) = known {
        cx.selected = None;
        known.file
    } else {
        let (capture, surfaces, profile, port, tier, _) = target;
        // The last plan and the design server's state belong to the selected program.
        let kept = (cx.cache.take(), cx.retention.take());
        let whole = compile_loaded_once(
            cx,
            path,
            app_root,
            file.clone(),
            sources.clone(),
            (capture, surfaces, profile, port, tier, None),
            warned.as_deref_mut(),
            holes_out,
            refused,
        );
        (cx.cache, cx.retention) = kept;
        // The compile for the target gives this advice, or not when the target refuses `delete=`.
        if let Some(warned) = warned.as_deref_mut().filter(|_| cx.page_target.is_some()) {
            warned.retain(|warning| warning.id != "lower-row-delete-button");
        }
        let selected = cx.selected.take().expect("only this function takes it");
        if checking {
            if whole.is_ok() && refused.data_words.is_empty() {
                cx.checked = Some(CheckedSelection {
                    target: cx.page_target.clone(),
                    manifest: sources.manifest_bytes,
                    whole: file,
                    file: selected,
                });
            }
            return whole;
        }
        whole?;
        selected
    };
    let mut own = Vec::new();
    let (refuse_whole, mut took_whole) = (cx.refuse_whole, false);
    let mut compile = |file, sources, own: &mut Vec<CompileError>| {
        compile_loaded_once(
            cx,
            path,
            app_root,
            file,
            sources,
            target,
            (warned.is_some() || admitting).then_some(own),
            None,
            &mut sources::Refused::default(),
        )
    };
    let result = compile(*selected, sources.clone(), &mut own).or_else(|errors| {
        if refuse_whole {
            return Err(errors);
        }
        own.clear();
        let mut sources = sources;
        sources.select_map_layers(&file);
        let whole = compile(file, sources, &mut own).inspect(|_| took_whole = true);
        whole.map_err(|_| errors)
    });
    cx.took_whole = took_whole;
    // Leaving out an arm adds no list steps. The compile of the whole program names their limits,
    // and a check groups them by input.
    own.retain(|warning| warning.id != "lower-termination-bound");
    if let Some(warned) = warned {
        own.retain(|warning| !warned.contains(warning));
        warned.append(&mut own);
    } else {
        cx.target_warnings = own;
    }
    result
}

/// [`declare_inferred_types`] from the whole program, for a reader that does not lower it.
pub(crate) fn infer_selected_types(
    selected: &mut File,
    whole: &File,
    strings: Option<std::sync::Arc<contract_types::strings::Strings>>,
) {
    let style = contract_lower::tags::style;
    if let Ok(checked) = contract_types::check_all_for_verification(whole, style, strings) {
        declare_inferred_types(selected, &checked);
    }
}

/// Write the types that `checked` inferred into the declarations of `selected` that name none. An
/// arm that is left out can hold the only call or write that settles one.
pub(super) fn declare_inferred_types(selected: &mut File, checked: &contract_types::Checked<'_>) {
    let written = |ty: &contract_types::Ty, span| {
        let ty = Some(ty).filter(|ty| ty.is_complete())?;
        previews::ty_to_type_expr(ty, span)
    };
    // The types of the root follow its expansion, which has the router before its states.
    let root = std::iter::once(&checked.expanded.root);
    let components = root.chain(checked.file.components.iter().skip(1));
    for (component, types) in components.zip(&checked.types.components) {
        let mut owners = selected.components.iter_mut();
        let Some(owner) = owners.find(|c| c.name == component.name) else {
            continue;
        };
        for (action, params) in component.actions.iter().zip(&types.actions) {
            let Some(own) = owner.actions.iter_mut().find(|a| a.name == action.name) else {
                continue;
            };
            for (param, ty) in own.params.iter_mut().zip(params) {
                param.ty = param.ty.take().or_else(|| written(ty, param.span));
            }
        }
        for (state, ty) in component.states.iter().zip(&types.slots) {
            let empty = matches!(&state.expr, Expr::None(_))
                || matches!(&state.expr, Expr::List(items, _) if items.is_empty());
            let own = owner.states.iter_mut().find(|s| s.name == state.name);
            if let (Some(own), Some(ty)) = (own.filter(|_| empty), written(ty, state.span)) {
                own.expr = Expr::Typed(Box::new(state.expr.clone()), ty, state.span);
            }
        }
    }
}

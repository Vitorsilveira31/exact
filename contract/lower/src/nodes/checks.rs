use super::*;

impl Lowerer<'_> {
    pub(super) fn check_dialog_bind(
        &mut self,
        tag: &str,
        expanded: &mut std::borrow::Cow<'_, [Attr]>,
        arm: Option<ArmsId>,
    ) -> Result<(), LowerError> {
        if tag == "dialog" {
            if let Some(pos) = expanded.iter().position(|a| a.name == "bind") {
                let a = expanded.to_mut().remove(pos);
                if let Some(sites) = &mut self.sites {
                    sites.dialog_bind.get_or_insert(a.span);
                }
                if self.cx.shortcut_platform == Some("tvos") {
                    return err("lower-attr-tag", "This host does not support dialog `bind`. Use an explicit confirmation view.", a.span);
                }
                let mut owner = arm;
                while let Some(id) = owner {
                    let plan = self.b.plan();
                    let region = plan.region(plan.arm(id).region);
                    if region.kind == exact_plan::RegionKind::Each {
                        return err("lower-attr-tag", "Put the dialog with `bind` outside the repeated rows, beside their container.", a.span);
                    }
                    owner = region.arm;
                }
            }
        }
        Ok(())
    }

    pub(super) fn check_field_and_menu(
        &mut self,
        tag: &str,
        parent_tag: Option<&str>,
        expanded: &[Attr],
        span: &Span,
        t: &tags::Tag,
    ) -> Result<(), LowerError> {
        decorations::check_field(tag, expanded)?;
        if let Some(atoms) = atoms::check_field(tag, expanded)? {
            if let Some(sites) = &mut self.sites {
                sites.atoms.get_or_insert(atoms);
                if !expanded.iter().any(|a| a.name == "atomFaces") {
                    sites.undrawn_atoms.get_or_insert(atoms);
                }
                let has = |name| expanded.iter().any(|a| a.name == name);
                let styled = atoms::is_markdown(expanded) || has("atompress");
                if tag == "textarea" && styled {
                    sites.apple_atoms.get_or_insert(atoms);
                }
            }
        }
        values::check_paragraph_dirs(tag, expanded)?;
        menus::check_menu_remove(expanded, parent_tag.is_none())?;
        menus::check_menu_keys(expanded, parent_tag.is_none())?;
        self.anchors.record(
            expanded,
            self.cx.shortcut_platform,
            t.node_type != NodeType::Head,
        )?;
        menus::check_invoker(tag, expanded)?;
        crate::tips::check(&mut self.cx, expanded, *span)?;
        crate::alert_parts::check_authored(expanded)?;
        tags::check_exclusion(t, expanded, self.parent_positioned)?;
        Ok(())
    }

    pub(super) fn check_inline_content<'a>(
        &self,
        tag: &str,
        parent_tag: Option<&str>,
        attrs: &[Attr],
        expanded: &'a [Attr],
        in_text: bool,
        in_svg: bool,
    ) -> Result<Option<&'a Attr>, LowerError> {
        let vertical =
            shorthands::check_writing_mode(expanded, tag == "text" && !in_text && !in_svg)?;
        if vertical.is_some() {
            shorthands::check_vertical_spacing(expanded)?;
            // A class choice can already have split logical pairs into physical sides.
            if let Some(class) = attrs.iter().find(|a| a.name == "class") {
                let tree = contract_syntax::class::fold_expr(&class.value);
                for (name, _) in contract_syntax::class::style_names(&tree) {
                    if let Some(rows) = self.styles.get(name) {
                        shorthands::check_vertical_spacing(rows)?;
                    }
                }
            }
        }
        shorthands::check_text_box(tag, parent_tag, expanded, vertical.is_some())?;
        // @ref LLP 1011.002 D3 — the one box `vertical-align` moves.
        let inline_image = tag == "image" && parent_tag.is_some_and(tags::paragraph);
        crate::images::check_tag(tag, expanded, self.cx.shortcut_platform)?;
        if inline_image {
            crate::images::check_box_in_text(expanded)?;
        }
        if let Some(a) = expanded.iter().find(|a| a.name == "vertical-align") {
            if !inline_image && !matches!(tag, "th" | "td") {
                return err(
                    "lower-attr-tag",
                    format!(
                        "`vertical-align` aligns an `image` in a paragraph's text or a table cell's content, not `{tag}`"
                    ),
                    a.span,
                );
            }
        }
        // @ref LLP 1034 §8 — an inline run paints in its paragraph's
        // scheme: no host gives a run an appearance of its own.
        if in_text && matches!(tag, "text" | "strong" | "em" | "time") {
            if let Some(a) = expanded.iter().find(|a| a.name == "color-scheme") {
                return Err(LowerError {
                            id: "lower-attr-tag",
                            message: "`color-scheme` on an inline `text` run: a run paints in its paragraph's scheme; set it on the paragraph or a box above".into(),
                            span: a.span,
                        });
            }
            if let Some(a) = expanded.iter().find(|a| a.name == "truncationchange") {
                return Err(LowerError {
                    id: "lower-attr-tag",
                    message: "`truncationchange` on an inline `text` run: the whole paragraph is cut, not a run of it. Put it on the paragraph".into(),
                    span: a.span,
                });
            }
        }
        Ok(vertical)
    }

    pub(super) fn check_control_attributes(
        &mut self,
        tag: &str,
        parent_tag: Option<&str>,
        expanded: &[Attr],
        kind: Option<&str>,
    ) -> Result<(), LowerError> {
        search::check_results(tag, parent_tag, expanded)?;
        search::check_placement(tag, self.in_header, expanded)?;
        if let Some(axis) = expanded.iter().find(|a| a.name == "-exact-bar-axis") {
            if let Some(sites) = &mut self.sites {
                sites.bar_axis.get_or_insert(axis.span);
            }
            if !(self.in_header || self.in_bottom_toolbar) || tag != "button" {
                return Err(LowerError {
                    id: "lower-attr-tag",
                    message: "Use `-exact-bar-axis` on a button in an iOS header or bottom toolbar. Remove it elsewhere.".into(),
                    span: axis.span,
                });
            }
        }
        search::check_scopes(tag, self.in_header, expanded)?;
        controls::check_slider_values(kind, expanded)?;
        controls::check_suggestions(tag, kind, expanded)?;
        crate::overflow::check_clip_margin(tag, expanded)?;
        Ok(())
    }
}

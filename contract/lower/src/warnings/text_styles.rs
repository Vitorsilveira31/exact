use contract_syntax::{Attr, Span};

/// Effective text sizing and native control boundaries from lowering. A reused
/// source site whose own style differs between instances stays unknown. The tag
/// distinguishes a button from the title synthesized at the same source span.
pub(crate) type TextStyles = std::collections::BTreeMap<(Span, u32, String), Option<TextStyle>>;

#[derive(Clone, PartialEq)]
pub(crate) struct TextStyle {
    pub(crate) native: Option<bool>,
    pub(crate) font: Option<Attr>,
    pub(crate) layout: Vec<Attr>,
    /// The lowered parent includes list cards and swipe scrollers absent from the source.
    pub(crate) parent_horizontal_flex: Option<bool>,
}

impl crate::Lowerer<'_> {
    pub(crate) fn record_text_style(
        &mut self,
        tag: &str,
        native: Option<bool>,
        expanded: &[Attr],
        span: Span,
        instance: u32,
    ) {
        if let Some(styles) = &mut self.text_styles {
            let mut style = TextStyle {
                native,
                parent_horizontal_flex: self.parent_horizontal_flex,
                font: expanded
                    .iter()
                    .rev()
                    .find(|a| matches!(a.name.as_str(), "font" | "font-size"))
                    .cloned(),
                layout: expanded
                    .iter()
                    .filter(|a| {
                        matches!(
                            a.name.as_str(),
                            "width"
                                | "min-width"
                                | "max-width"
                                | "display"
                                | "position"
                                | "flex"
                                | "flex-direction"
                                | "flex-basis"
                                | "flex-grow"
                                | "popover"
                        )
                    })
                    .cloned()
                    .collect(),
            };
            styles
                .entry((span, instance, tag.to_owned()))
                .and_modify(|known| {
                    // A shared slot can have different parents but the same own style.
                    if let Some(previous) = known.as_mut() {
                        if previous.parent_horizontal_flex != style.parent_horizontal_flex {
                            previous.parent_horizontal_flex = None;
                            style.parent_horizontal_flex = None;
                        }
                    }
                    if known.as_ref() != Some(&style) {
                        *known = None;
                    }
                })
                .or_insert(Some(style));
        }
    }
}

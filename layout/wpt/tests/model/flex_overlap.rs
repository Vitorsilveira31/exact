//! A space written to an empty span in a nested flex column.
use super::{baseline::independent_axes, css_whitespace, Build, Child};
use crate::mutations::{ElementRef, ScriptAction};
use exact_layout::*;

impl Build<'_, '_, '_> {
    /// Admits a layout read, one `innerText = " "` and one check of the height
    /// of an item with `flex: 1; min-height: 0`.
    ///
    /// The item is in a column in a row in a column, all of automatic height,
    /// so its height is that of its line (CSS Flexbox 1 §9.2, §9.7). Its line
    /// has one word and the span, which share a line height in whole pixels.
    /// No glyph advance reaches the checked height.
    pub(super) fn flex_overlap(&mut self) -> Option<()> {
        let [ScriptAction::ForceLayout, ScriptAction::SetText { target, value }, ScriptAction::Check { selectors, .. }] =
            self.doc.actions.as_slice()
        else {
            return None;
        };
        let ElementRef::Id(id) = target else {
            return None;
        };
        let span = self.doc.unique_id(id)?;
        let mut ancestors = self.doc.ancestors(span);
        let [item, column, row, outer, body] = std::array::from_fn(|_| ancestors.next());
        let (item, column, row, outer, body) = (item?, column?, row?, outer?, body?);
        if value != " "
            || self.doc.elements[body].name != "body"
            || self.doc.select_indices(selectors) != [outer]
            || !self.doc.stable_when_logging()
            || self.before_boxes.iter().any(Option::is_some)
            || !crate::compare::box_size_attributes(self.doc, |i, axis| i == item && axis == 1)
            || !self.flex_container(outer, FlexDirection::Column)
            || !self.flex_container(row, FlexDirection::Row)
            || !self.flex_container(column, FlexDirection::Column)
            || self.element_children(outer)? != [row]
            || self.element_children(row)? != [column]
            || !self.growing_item(item)
            || !self.inline_span(span, item)
        {
            return None;
        }
        let [first, sibling] = self.element_children(column)?[..] else {
            return None;
        };
        let text = &self.computed[item].text;
        let height = text.used_line_height()?;
        if first != item
            || !matches!(self.doc.elements[item].children.as_slice(),
                [Child::Text(t), Child::Element(id)] if word(t) && *id == span)
            || !matches!(self.doc.elements[sibling].children.as_slice(),
                [Child::Text(t)] if word(t))
            || !self.plain_block(sibling)
            || self.computed[sibling].text != *text
            || height <= LayoutUnit::ZERO
            || height.raw() % LayoutUnit::SCALE != 0
        {
            return None;
        }
        self.glyphs.insert(' ', self.font.glyph(' ')?);
        let line = LeafMetrics::fixed([LayoutUnit::ZERO, height]);
        self.fixed_lines.extend([(item, line), (sibling, line)]);
        self.overlap_span = Some(span);
        // The lines of other paragraphs move the container but not the item's height.
        for child in &self.doc.elements[body].children {
            if let Child::Element(id) = child {
                let node = &self.doc.elements[*id];
                if node.name == "p"
                    && self.plain_block(*id)
                    && node.children.iter().all(|c| matches!(c, Child::Text(_)))
                {
                    self.independent_text.insert(*id);
                }
            }
        }
        Some(())
    }

    fn element_children(&self, parent: usize) -> Option<Vec<usize>> {
        self.doc.elements[parent]
            .children
            .iter()
            .filter_map(|child| match child {
                Child::Text(t) if css_whitespace(t) => None,
                Child::Text(_) => Some(None),
                Child::Element(id) => Some(Some(*id)),
            })
            .collect()
    }

    /// A static horizontal box of automatic size whose text has initial values
    /// except for its font and line height.
    fn plain(&self, index: usize, style: &BoxStyle) -> bool {
        let text = &self.computed[index].text;
        independent_axes(style)
            && style.position == Position::Static
            && style.writing == Writing::default()
            && style.size == [LengthValue::Auto; 2]
            && *text
                == TextStyle {
                    font: text.font.clone(),
                    line_height: text.line_height,
                    lang: text.lang.clone(),
                    unicode_bidi: text.unicode_bidi,
                    ..Default::default()
                }
    }

    fn plain_block(&self, index: usize) -> bool {
        let style = &self.computed[index].style;
        style.display == Display::Block && self.plain(index, style)
    }

    fn flex_container(&self, index: usize, direction: FlexDirection) -> bool {
        let style = &self.computed[index].style;
        style.display == Display::Flex
            && style.flex_direction == direction
            && style.flex_wrap == FlexWrap::Nowrap
            && self.plain(index, style)
    }

    /// A block with `flex: 1; min-height: 0` that is otherwise plain.
    fn growing_item(&self, index: usize) -> bool {
        let style = &self.computed[index].style;
        let rest = BoxStyle {
            flex_grow: 0.,
            flex_basis: LengthValue::Auto,
            min_size: [style.min_size[0], LengthValue::Auto],
            ..style.clone()
        };
        style.display == Display::Block
            && style.flex_grow == 1.
            && matches!(style.flex_basis, LengthValue::AuthoredPercent(p) if p.is_zero())
            && style.min_size[1] == LengthValue::Px(0.)
            && self.plain(index, &rest)
    }

    /// An empty span at `top: 1px` with no box edges and the item's text style.
    fn inline_span(&self, span: usize, item: usize) -> bool {
        let node = &self.doc.elements[span];
        let auto = LengthValue::Auto;
        node.name == "span"
            && node.children.is_empty()
            && self.computed[span].style
                == BoxStyle {
                    display: Display::Inline,
                    position: Position::Relative,
                    inset: [LengthValue::Px(1.), auto, auto, auto],
                    ..Default::default()
                }
            && self.computed[span].text
                == TextStyle {
                    unicode_bidi: UnicodeBidi::Normal,
                    ..self.computed[item].text.clone()
                }
    }
}

/// `add_fixed_lines` gives each such word one line.
fn word(text: &str) -> bool {
    !text.is_empty() && text.bytes().all(|c| c.is_ascii_alphanumeric())
}

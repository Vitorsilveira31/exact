use super::*;

/// Whether an element offers the presses of other buttons to assistive technology.
pub fn access_actions(plan: &Plan) -> bool {
    binds_property(plan, crate::vocab::PropId::AccessibilityActions)
}

/// Whether an app has a table, builds its own list box, tree or grid, or describes the place of an
/// element in one. A role that the plan does not close can be one of them.
pub fn access_sets(plan: &Plan) -> bool {
    use crate::vocab::PropId;
    plan.bindings.iter().any(|b| {
        let Some(prop) = PropId::from_wire(b.id).filter(|_| b.kind == BindingKind::Prop) else {
            return false;
        };
        let mut set = prop.widget_aria().is_some();
        if prop == PropId::AccessibilityRole {
            let closed = closed_words(plan, &b, |words| {
                set |= words
                    .split_ascii_whitespace()
                    .any(|word| matches!(word, "listbox" | "table" | "tree" | "grid" | "treegrid"));
            });
            set |= !closed;
        }
        // The plan inspection refuses a table whose tag is not fixed.
        if prop == PropId::SemanticTag {
            closed_words(plan, &b, |word| set |= word == "table");
        }
        set
    })
}

/// Whether an element is on or off: a checkbox, a switch, or an element that has or can get a role of one.
pub fn two_states(plan: &Plan) -> bool {
    needs_toggle(plan)
        || plan.bindings.iter().any(|b| {
            let mut found = false;
            b.is_prop(crate::vocab::PropId::AccessibilityRole)
                && (!closed_words(plan, &b, |words| {
                    found |= words.split_ascii_whitespace().any(|word| {
                        matches!(
                            word.to_ascii_lowercase().as_str(),
                            "checkbox" | "switch" | "radio" | "menuitemcheckbox" | "menuitemradio"
                        )
                    });
                }) || found)
        })
}

/// Whether a button or link opens a hint.
pub fn interest_hints(plan: &Plan) -> bool {
    binds_property(plan, crate::vocab::PropId::Interestfor)
}

/// Whether an element has a description that assistive technology reads after its name.
pub fn descriptions(plan: &Plan) -> bool {
    binds_property(plan, crate::vocab::PropId::AccessibilityHint)
}

/// Whether an element offers a description list to assistive technology.
pub fn access_details(plan: &Plan) -> bool {
    binds_property(plan, crate::vocab::PropId::AccessibilityDetails)
}

/// Whether a text says how a screen reader reads it.
pub fn speak_as(plan: &Plan) -> bool {
    binds_property(plan, crate::vocab::PropId::AccessibilitySpeakAs)
}

/// Whether a button chooses how to handle the click that activates its window.
pub fn accepts_first_click(plan: &Plan) -> bool {
    binds_property(plan, crate::vocab::PropId::AcceptsFirstClick)
}

/// Whether a box moves the window by its empty space.
pub fn app_region(plan: &Plan) -> bool {
    binds_property(plan, crate::vocab::PropId::AppRegion)
}

/// Whether an element can fly in from another place (LLP 1013.000).
pub fn shared_elements(plan: &Plan) -> bool {
    binds_property(plan, crate::vocab::PropId::SharedElement)
}

/// Whether a `:hover` block writes something that a native host draws.
pub fn hover_looks(plan: &Plan) -> bool {
    draws_look(plan, 1)
}

/// Whether a `:focus-visible` block writes something that a native host draws.
pub fn focus_looks(plan: &Plan) -> bool {
    draws_look(plan, 2)
}

/// Whether a block of the state `held` writes something that a native host draws. It draws no
/// `box-shadow` and no `outline`.
pub(super) fn draws_look(plan: &Plan, held: u8) -> bool {
    use crate::vocab::StyleId as S;
    let looks = plan.looks.iter().filter(|look| look.held() == held);
    let rows = looks.flat_map(|look| look.bindings.iter());
    rows.filter_map(|id| plan.binding(id).style_id()).any(|id| {
        matches!(
            id,
            S::BackgroundColor
                | S::TextColor
                | S::Opacity
                | S::Scale
                | S::BorderColorTop
                | S::BorderColorRight
                | S::BorderColorBottom
                | S::BorderColorLeft
        )
    })
}

/// Whether a catalog or a lang attribute sets the language of the text.
pub fn text_language(plan: &Plan) -> bool {
    plan.locale.is_some() || declares_text_language(plan)
}

/// Only an authored lang attribute requires a host that can typeset each run in its language.
pub fn declares_text_language(plan: &Plan) -> bool {
    binds_property(plan, crate::vocab::PropId::Lang)
}

/// Whether an element has a setting that a screen reader takes beside its name and description.
pub fn access_options(plan: &Plan) -> bool {
    input_labels(plan) || activation_point(plan) || button_value(plan)
}

/// Whether a keyed list offers a named subset to VoiceOver.
pub fn list_rotors(plan: &Plan) -> bool {
    binds_property(plan, crate::vocab::PropId::ListRotor)
}

/// Whether a button has other names for Voice Control.
pub fn input_labels(plan: &Plan) -> bool {
    binds_property(plan, crate::vocab::PropId::AccessibilityInputLabels)
}

/// Whether a button has a value for a screen reader to read after its name.
pub fn button_value(plan: &Plan) -> bool {
    binds_property(plan, crate::vocab::PropId::AccessibilityValue)
}

/// Whether an element says where VoiceOver's touch starts.
pub fn activation_point(plan: &Plan) -> bool {
    binds_property(plan, crate::vocab::PropId::AccessibilityActivationPoint)
}

pub fn scroller_style(plan: &Plan) -> bool {
    binds_property(plan, crate::vocab::PropId::ScrollerStyle)
}

/// Whether a `scroll` draws its content past the edges beside its axis.
pub fn scroll_clip_margin(plan: &Plan) -> bool {
    binds_property(plan, crate::vocab::PropId::ScrollClipMargin)
}

/// Whether a page asks its sheet to reach the top of the screen.
pub fn full_size_content(plan: &Plan) -> bool {
    binds_property(plan, crate::vocab::PropId::NavigationFullSizeContent)
}

/// Whether a `scroll` lets a person zoom its child.
pub fn max_zoom(plan: &Plan) -> bool {
    binds_property(plan, crate::vocab::PropId::MaxZoom)
}

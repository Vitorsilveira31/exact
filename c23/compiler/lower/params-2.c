// contract/lower/src/params.rs
#include "lower.h"

// The refusal of a param at `span`.
static void params_refuse(struct lower_error_list *errors, struct slice id, struct slice message,
                          struct syntax_span span) {
    PUSH(errors, ((struct lower_error){id, message, span}));
}

// params.rs:341-414
struct lower_error_list_size_list_pair params_declared(struct param_token_list params) {
    struct lower_error_list errors = {};
    struct size_list unkinded = {};
    for (uint32_t i = 0; i < params.count; i++) {
        const struct param_token *t = &params.at[i];
        const struct component_param *p = &t->param;
        if (!slice_list_has(PARAMS_KINDS, p->kind)) {
            params_refuse(&errors, TEXT("forma-param-kind"),
                          format("param `{}`: `{}` is no kind ({})", t->full, p->kind,
                                 slice_join(PARAMS_KINDS, TEXT(", "))),
                          p->span);
            PUSH(&unkinded, i);
            continue;
        }
        const struct param_value *control_value = component_param_attr(p, TEXT("control"));
        struct slice_option control = {};
        if (control_value)
            control = (struct slice_option){true, param_value_text(control_value)};
        if (control.some && !slice_list_has(params_controls(p->kind), control.value))
            params_refuse(&errors, TEXT("forma-param-control"),
                          format("param `{}`: a {} takes `control=` {}, not `{}`", t->full, p->kind,
                                 slice_join(params_controls(p->kind), TEXT(", ")), control.value),
                          p->span);
        bool select = control.some && slice_is(control.value, "select");
        bool has_options = component_param_attr(p, TEXT("options")) != nullptr;
        if (select && !has_options)
            params_refuse(&errors, TEXT("forma-param-control"),
                          format("param `{}`: `control=\"select\"` takes its choices as `options=\"a|b\"`, "
                                 "tokens of its kind",
                                 t->full),
                          p->span);
        else if (!select && has_options)
            params_refuse(
                &errors, TEXT("forma-param-control"),
                format("param `{}`: `options` are a `select`'s choices: say `control=\"select\"`", t->full),
                p->span);
        struct f64_f64_pair_slice_result_option range_ = params_range(p);
        if (range_.some) {
            if (!slice_in(p->kind, "length", "number", "duration"))
                params_refuse(
                    &errors, TEXT("forma-param-range"),
                    format("param `{}`: a {} has no range; a length (px), a number or a duration (ms) does",
                           t->full, p->kind),
                    p->span);
            else if (!range_.value.ok)
                params_refuse(&errors, TEXT("forma-param-range"),
                              format("param `{}`: {}", t->full, range_.value.error), p->span);
        }
        const struct param_value *step = component_param_attr(p, TEXT("step"));
        if (step) {
            struct f64_option n = params_number(step);
            if (!n.some || n.value <= 0.0 || !isfinite(n.value))
                params_refuse(&errors, TEXT("forma-param-step"),
                              format("param `{}`: `step` is a positive number", t->full), p->span);
        }
        const struct param_value *priority = component_param_attr(p, TEXT("priority"));
        if (priority) {
            struct f64_option n = params_number(priority);
            if (!(n.some && (n.value == 1.0 || n.value == 2.0 || n.value == 3.0)))
                params_refuse(
                    &errors, TEXT("forma-param-priority"),
                    format("param `{}`: `priority` is 1 (surfaced first), 2 or 3 (behind \"more\")", t->full),
                    p->span);
        }
    }
    return (struct lower_error_list_size_list_pair){errors, unkinded};
}

// params.rs:422-429
struct lower_error_list params_folded(struct param_token_list params, const struct folding *folding,
                                      struct slice_syntax_span_pair_list overridden,
                                      struct syntax_span_option written) {
    struct params_folded by_name = params_folded_new(folding);
    return params_folded_in(params, &by_name, overridden, written);
}

// params.rs:441-448
struct params_folded params_folded_new(const struct folding *folding) {
    struct params_folded out = {};
    // Filled from the back, so the first token of each name is the one kept.
    for (uint32_t i = folding->tokens.count; i-- > 0;)
        slice_forma_check_checked_ref_map_put(&out.tokens, folding->tokens.at[i].name,
                                              &folding->tokens.at[i]);
    for (uint32_t i = 0; i < folding->icons.count; i++)
        slice_set_add(&out.icons, folding->icons.at[i].name);
    return out;
}

// params.rs:452-573
struct lower_error_list params_folded_in(struct param_token_list params, const struct params_folded *folding,
                                         struct slice_syntax_span_pair_list overridden,
                                         struct syntax_span_option written) {
    struct lower_error_list errors = {};
    // The span each token is set at, the first one in `overridden` for each token.
    struct slice_syntax_span_map set_by = {};
    for (uint32_t i = overridden.count; i-- > 0;)
        slice_syntax_span_map_put(&set_by, overridden.at[i].first, overridden.at[i].second);
    EACH (t, params) {
        const struct component_param *p = &t->param;
        const struct syntax_span *set = slice_syntax_span_map_get(set_by, t->token);
        struct syntax_span span = written.some ? written.value : set ? *set : p->default_span;
        // A value the design sets is checked as written, each at its line ([`written_ranges`]).
        bool ranged = written.some || !set;
        struct f64_f64_pair_slice_result_option range_ = params_range(p);
        if (ranged && range_.some && range_.value.ok) {
            struct f64_f64_pair bounds = range_.value.value;
            double low = bounds.first, high = bounds.second;
            const struct forma_check_checked **slot =
                slice_forma_check_checked_ref_map_get(folding->tokens, t->token);
            if (!slot)
                continue;
            const struct forma_check_checked *checked = *slot;
            EACH (v, checked->values) {
                // Over base names the design leaves unset, or one bare (stage 12 B2): each column's px,
                // the first outside said.
                struct slice_f32_pair_list_option based = {};
                if (slice_is(p->kind, "length") && v->kind == FORMA_MEASURE_VALUE_LENGTH
                    && (v->length.kind == MEASURE_LENGTH_BASE || v->length.kind == MEASURE_LENGTH_NAMED))
                    based = scale_ranged(measure_length_css(&v->length));
                // One a column doesn't fold: said here too, since the design server checks params without
                // lowering the theme, and as what it is, not as a unit.
                if (slice_is(p->kind, "length") && v->kind == FORMA_MEASURE_VALUE_LENGTH) {
                    struct slice_option column = scale_unfolded(measure_length_css(&v->length));
                    if (column.some) {
                        params_refuse(&errors, TEXT("forma-param-range"),
                                      format("param `{}` is `{}`, which doesn't fold to a length on {}: {}",
                                             t->full, forma_measure_value_css(v), column.value,
                                             SCALE_UNFOLDED),
                                      span);
                        break;
                    }
                }
                if (based.some) {
                    const struct slice_f32_pair *out = nullptr;
                    // In the kernel's precision: `0.1 × 16` is 1.6 there.
                    EACH (column, based.value)
                        if (column->second < (float)low || column->second > (float)high) {
                            out = column;
                            break;
                        }
                    if (out) {
                        params_refuse(&errors, TEXT("forma-param-range"),
                                      format("param `{}` is `{}`, {} on {}, outside its range {}..{}",
                                             t->full, forma_measure_value_css(v), scale_px(out->second),
                                             out->first, low, high),
                                      span);
                        break;
                    }
                    continue;
                }
                double n;
                if (slice_is(p->kind, "length")) {
                    if (v->kind != FORMA_MEASURE_VALUE_LENGTH || v->length.kind != MEASURE_LENGTH_PX) {
                        params_refuse(&errors, TEXT("forma-range-unit"),
                                      format("param `{}` is `{}`: a ranged length is px, so its range is "
                                             "checked at build; a `rem`, `em` or text style is not",
                                             t->full, forma_measure_value_css(v)),
                                      span);
                        break;
                    }
                    n = v->length.px;
                } else if (v->kind == FORMA_MEASURE_VALUE_NUMBER) {
                    n = v->number;
                } else if (v->kind == FORMA_MEASURE_VALUE_DURATION) {
                    n = v->duration;
                } else {
                    continue;
                }
                if (n < low || n > high) {
                    params_refuse(&errors, TEXT("forma-param-range"),
                                  format("param `{}` is {} in a tuple, outside its range {}..{}", t->full,
                                         forma_measure_value_css(v), low, high),
                                  span);
                    break;
                }
            }
        }
        const struct param_value *options = component_param_attr(p, TEXT("options"));
        if (options) {
            struct slice_list names = slice_split(param_value_text(options), TEXT("|"));
            EACH (item, names) {
                struct slice name = slice_trim(*item);
                struct slice_option kind = {};
                if (slice_is(p->kind, "icon")) {
                    if (slice_set_has(folding->icons, name))
                        kind = (struct slice_option){true, TEXT("icon")};
                } else {
                    const struct forma_check_checked **checked =
                        slice_forma_check_checked_ref_map_get(folding->tokens, name);
                    if (checked)
                        kind = (struct slice_option){true, measure_kind_name((*checked)->kind)};
                }
                if (!kind.some)
                    params_refuse(&errors, TEXT("forma-param-options"),
                                  format("param `{}`: option `{}` is no token of the design", t->full, name),
                                  span);
                else if (!slice_equal(kind.value, p->kind))
                    params_refuse(&errors, TEXT("forma-param-options"),
                                  format("param `{}`: option `{}` is a {} token, not a {}", t->full, name,
                                         kind.value, p->kind),
                                  span);
            }
        }
    }
    return errors;
}

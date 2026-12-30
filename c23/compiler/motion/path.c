// motion/src/path.rs
#include "motion.h"

// path.rs:48-50
bool path_value_interpolable(const struct path_value *self, const struct path_value *other) {
    if (self->value.count != other->value.count)
        return false;
    for (uint32_t i = 0; i < self->value.count; i++)
        if (self->value.at[i].verb != other->value.at[i].verb)
            return false;
    return true;
}

// path.rs:55-79
struct path_value path_value_lerp(const struct path_value *self, const struct path_value *to,
                                  double progress) {
    struct path_value out = {};
    for (uint32_t i = 0; i < self->value.count && i < to->value.count; i++) {
        const struct path_command *a = &self->value.at[i];
        const struct path_command *b = &to->value.at[i];
        struct path_command command = {.verb = a->verb};
        for (size_t j = 0; j < 7; j++) {
            bool flag = a->verb == 'A' && (j == 3 || j == 4);
            if (flag)
                command.args.at[j] = progress < 0.5 ? a->args.at[j] : b->args.at[j];
            else
                command.args.at[j] = a->args.at[j] + (b->args.at[j] - a->args.at[j]) * progress;
        }
        PUSH(&out.value, command);
    }
    return out;
}

// path.rs:82-84
bool path_value_is_finite(const struct path_value *self) {
    for (uint32_t i = 0; i < self->value.count; i++)
        for (size_t j = 0; j < 7; j++)
            if (!isfinite(self->value.at[i].args.at[j]))
                return false;
    return true;
}

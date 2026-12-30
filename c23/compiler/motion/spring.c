// motion/src/spring.rs
#include <float.h>
#include "motion.h"

#define REST_THRESHOLD 1e-3
#define MAX_DURATION 10.0

static struct spring_sample spring_config_sample_extreme(struct spring_config self, double displacement,
                                                         double velocity, double elapsed);
static struct spring_sample spring_config_sample_unscaled(struct spring_config self, double displacement,
                                                          double velocity, double elapsed);

// spring.rs:30-36
struct spring_config spring_config_default(void) {
    return (struct spring_config){.stiffness = 100.0, .damping = 10.0, .mass = 1.0};
}

// spring.rs:55-67
void spring_error_put(struct builder *b, struct spring_error self) {
    switch (self.kind) {
    case SPRING_ERROR_NON_FINITE:
        if (slice_is(self.non_finite, "stiffness"))
            put(b, TEXT("a spring's stiffness is finite"));
        else if (slice_is(self.non_finite, "damping"))
            put(b, TEXT("a spring's damping is finite"));
        else
            put(b, TEXT("a spring's mass is finite"));
        break;
    case SPRING_ERROR_NON_POSITIVE_STIFFNESS:
        put(b, TEXT("a spring's stiffness is above 0"));
        break;
    case SPRING_ERROR_NEGATIVE_DAMPING:
        put(b, TEXT("a spring's damping is 0 or more"));
        break;
    case SPRING_ERROR_NON_POSITIVE_MASS:
        put(b, TEXT("a spring's mass is above 0"));
        break;
    case SPRING_ERROR_OUT_OF_RANGE:
        put(b, TEXT("the spring's stiffness or damping is too large for its mass to compute its motion: "
                    "use a larger mass, or a smaller stiffness or damping"));
        break;
    }
}

// spring.rs:91-93
bool spring_sample_at_rest(struct spring_sample self) {
    return fabs(self.displacement) < REST_THRESHOLD && fabs(self.velocity) < REST_THRESHOLD;
}

// spring.rs:98-132
bool spring_config_validate(struct spring_config self, struct spring_error *error) {
    if (!isfinite(self.stiffness)) {
        *error = (struct spring_error){.kind = SPRING_ERROR_NON_FINITE, .non_finite = TEXT("stiffness")};
        return false;
    }
    if (!isfinite(self.damping)) {
        *error = (struct spring_error){.kind = SPRING_ERROR_NON_FINITE, .non_finite = TEXT("damping")};
        return false;
    }
    if (!isfinite(self.mass)) {
        *error = (struct spring_error){.kind = SPRING_ERROR_NON_FINITE, .non_finite = TEXT("mass")};
        return false;
    }
    if (self.stiffness <= 0.0) {
        *error = (struct spring_error){.kind = SPRING_ERROR_NON_POSITIVE_STIFFNESS};
        return false;
    }
    if (self.damping < 0.0) {
        *error = (struct spring_error){.kind = SPRING_ERROR_NEGATIVE_DAMPING};
        return false;
    }
    if (self.mass <= 0.0) {
        *error = (struct spring_error){.kind = SPRING_ERROR_NON_POSITIVE_MASS};
        return false;
    }
    double alpha = self.damping / (2.0 * self.mass);
    double omega_squared = self.stiffness / self.mass;
    double discriminant = alpha * alpha - omega_squared;
    if (!isfinite(alpha) || !isfinite(omega_squared) || !isfinite(discriminant)) {
        *error = (struct spring_error){.kind = SPRING_ERROR_OUT_OF_RANGE};
        return false;
    }
    const double elapsed_times[] = {0.0, 1.0 / SAMPLE_RATE, MAX_DURATION};
    const double velocities[] = {(double)FLT_MAX, -(double)FLT_MAX};
    for (size_t i = 0; i < sizeof elapsed_times / sizeof *elapsed_times; i++) {
        for (size_t j = 0; j < sizeof velocities / sizeof *velocities; j++) {
            struct spring_sample sample =
                spring_config_sample(self, (double)FLT_MAX, velocities[j], elapsed_times[i]);
            if (!isfinite(sample.displacement) || !isfinite(sample.velocity)) {
                *error = (struct spring_error){.kind = SPRING_ERROR_OUT_OF_RANGE};
                return false;
            }
        }
    }
    return true;
}

// spring.rs:141-150
struct spring_sample spring_config_sample(struct spring_config self, double displacement, double velocity,
                                          double elapsed) {
    struct regime regime = regime_new(self);
    return lane_sample_at(lane_new(regime, displacement, velocity), regime_at(regime, elapsed), self,
                          displacement, velocity, elapsed);
}

// The restored value of a unit-sized release, or f64::MAX with its sign when the product overflows.
// spring.rs:164-170
static double spring_restore(double value, double scale) {
    double scaled = value * scale;
    return isinf(scaled) ? copysign(DBL_MAX, scaled) : scaled;
}

// spring.rs:152-178
static struct spring_sample spring_config_sample_extreme(struct spring_config self, double displacement,
                                                         double velocity, double elapsed) {
    if (elapsed == 0.0)
        return (struct spring_sample){.displacement = displacement, .velocity = velocity};
    double scale = fmax(fabs(displacement), fabs(velocity));
    if (scale > (double)FLT_MAX) {
        // The oscillator is linear in both initial values. Evaluate a
        // unit-sized release, then bound a result beyond f64's range.
        struct spring_sample unit =
            spring_config_sample_unscaled(self, displacement / scale, velocity / scale, elapsed);
        return (struct spring_sample){.displacement = spring_restore(unit.displacement, scale),
                                      .velocity = spring_restore(unit.velocity, scale)};
    }
    return spring_config_sample_unscaled(self, displacement, velocity, elapsed);
}

// spring.rs:180-236
static struct spring_sample spring_config_sample_unscaled(struct spring_config self, double displacement,
                                                          double velocity, double elapsed) {
    double alpha = self.damping / (2.0 * self.mass);
    double omega_squared = self.stiffness / self.mass;
    double discriminant = alpha * alpha - omega_squared;
    double epsilon = omega_squared * 1.0e-12;
    double x, v;
    if (discriminant < -epsilon) {
        double decay = math_exp(-alpha * elapsed);
        double omega_d = math_sqrt(-discriminant);
        double a = displacement;
        double b = (velocity + alpha * displacement) / omega_d;
        double phase = omega_d * elapsed;
        double cosine = math_cos(phase);
        double sine = math_sin(phase);
        if (isfinite(b)) {
            x = decay * (a * cosine + b * sine);
            v = decay * ((-alpha * a + b * omega_d) * cosine + (-alpha * b - a * omega_d) * sine);
        } else {
            // The coefficient can overflow for a tiny frequency even
            // though its product with sin(omega_d * elapsed) is finite.
            double sine_over_omega = sine / omega_d;
            x = decay * (a * cosine + velocity * sine_over_omega + alpha * a * sine_over_omega);
            v = decay
                * (velocity * cosine - alpha * velocity * sine_over_omega
                   - omega_squared * a * sine_over_omega);
        }
    } else if (fabs(discriminant) <= epsilon) {
        double decay = math_exp(-alpha * elapsed);
        double a = displacement;
        double b = velocity + alpha * displacement;
        x = decay * (a + b * elapsed);
        v = decay * (b - alpha * (a + b * elapsed));
    } else {
        double root = math_sqrt(discriminant);
        double r1 = -omega_squared / (alpha + root);
        double r2 = -alpha - root;
        double e1 = math_exp(r1 * elapsed);
        double e2 = math_exp(r2 * elapsed);
        double phi = -e1 * math_expm1((r2 - r1) * elapsed) / (r1 - r2);
        double moving = velocity - r1 * displacement;
        x = displacement * e1 + moving * phi;
        v = r1 * displacement * e1 + moving * (r1 * phi + e2);
    }
    return (struct spring_sample){.displacement = x, .velocity = v};
}

// spring.rs:287-290
double spring_config_settle_time(struct spring_config self, double displacement, double velocity) {
    struct regime regime = regime_new(self);
    return lane_settle_time(lane_new(regime, displacement, velocity), regime, self, displacement, velocity);
}

// spring.rs:309-328
struct regime regime_new(struct spring_config config) {
    double alpha = config.damping / (2.0 * config.mass);
    double omega_squared = config.stiffness / config.mass;
    double disc = alpha * alpha - omega_squared;
    double eps = omega_squared * 1.0e-12;
    if (disc < -eps)
        return (struct regime){.kind = REGIME_UNDER, .under = {.alpha = alpha, .omega_d = math_sqrt(-disc)}};
    if (fabs(disc) <= eps)
        return (struct regime){.kind = REGIME_CRIT, .crit = alpha};
    double root = math_sqrt(disc);
    return (struct regime){.kind = REGIME_OVER, .over = {.r1 = -alpha + root, .r2 = -alpha - root}};
}

// spring.rs:331-340
struct time_eval regime_at(struct regime self, double t) {
    switch (self.kind) {
    case REGIME_UNDER: {
        double phase = self.under.omega_d * t;
        return (struct time_eval){.kind = TIME_EVAL_UNDER,
                                  .under = {.first = math_exp(-self.under.alpha * t),
                                            .second = math_cos(phase),
                                            .third = math_sin(phase)}};
    }
    case REGIME_CRIT:
        return (struct time_eval){.kind = TIME_EVAL_CRIT,
                                  .crit = {.first = math_exp(-self.crit * t), .second = t}};
    case REGIME_OVER:
        return (struct time_eval){
            .kind = TIME_EVAL_OVER,
            .over = {.first = math_exp(self.over.r1 * t), .second = math_exp(self.over.r2 * t)}};
    }
    UNREACHABLE("a regime is one of three");
}

// spring.rs:354-382
struct lane lane_new(struct regime regime, double d, double v) {
    switch (regime.kind) {
    case REGIME_UNDER: {
        double alpha = regime.under.alpha, omega_d = regime.under.omega_d;
        double b = (v + alpha * d) / omega_d;
        return (struct lane){.a = d, .b = b, .vc = -alpha * d + b * omega_d, .vs = -alpha * b - d * omega_d};
    }
    case REGIME_CRIT:
        return (struct lane){.a = d, .b = v + regime.crit * d, .vc = regime.crit, .vs = 0.0};
    case REGIME_OVER: {
        double r1 = regime.over.r1, r2 = regime.over.r2;
        double c1 = (v - r2 * d) / (r1 - r2);
        double c2 = d - c1;
        return (struct lane){.a = c1, .b = c2, .vc = c1 * r1, .vs = c2 * r2};
    }
    }
    UNREACHABLE("a regime is one of three");
}

// spring.rs:385-412
struct spring_sample lane_sample_at(struct lane self, struct time_eval time,
                                           struct spring_config config, double d, double v, double t) {
    double x, vel;
    switch (time.kind) {
    case TIME_EVAL_UNDER:
        x = time.under.first * (self.a * time.under.second + self.b * time.under.third);
        vel = time.under.first * (self.vc * time.under.second + self.vs * time.under.third);
        break;
    case TIME_EVAL_CRIT: {
        double pos = self.a + self.b * time.crit.second;
        x = time.crit.first * pos;
        vel = time.crit.first * (self.b - self.vc * pos);
        break;
    }
    case TIME_EVAL_OVER:
        x = self.a * time.over.first + self.b * time.over.second;
        vel = self.vc * time.over.first + self.vs * time.over.second;
        break;
    }
    if (isfinite(x) && isfinite(vel))
        return (struct spring_sample){.displacement = x, .velocity = vel};
    return spring_config_sample_extreme(config, d, v, t);
}

// spring.rs:414-422
double lane_settle_time(struct lane self, struct regime regime, struct spring_config config, double d,
                        double v) {
    for (uint32_t n = 0; n < (uint32_t)(MAX_DURATION * SAMPLE_RATE); n++) {
        double t = n / SAMPLE_RATE;
        if (spring_sample_at_rest(lane_sample_at(self, regime_at(regime, t), config, d, v, t)))
            return t;
    }
    return MAX_DURATION;
}

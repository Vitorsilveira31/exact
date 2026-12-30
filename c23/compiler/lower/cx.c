// contract/lower/src/cx.rs
#include "lower.h"

// The bits of a double, as `f64::to_bits`. `double_bits` is not reachable from the lower headers.
static uint64_t f64_bits(double n) {
    uint64_t bits;
    memcpy(&bits, &n, sizeof bits);
    return bits;
}

// The digest of the file at `path`, or none when the file cannot be read.
static struct u8_x32_option asset_file_digest(struct slice path) {
    struct u8_list bytes = {};
    struct file_error error = {};
    if (!file_read(path, &bytes, &error))
        return (struct u8_x32_option){};
    return (struct u8_x32_option){true, cx_digest(bytes)};
}

// cx.rs:130-148
// Whether the file an asset names still has the bytes that were read for it.
static bool asset_read_matches(const struct asset_read *asset) {
    switch (asset->kind) {
    case ASSET_READ_SVG:
        return u8_x32_option_equal(asset_file_digest(asset->svg.first), asset->svg.second);
    case ASSET_READ_PACKAGE_ICON: {
        struct u8_list bytes = {};
        struct unread error = {};
        if (!confined_read(asset->package_icon.path, asset->package_icon.root, &bytes, &error))
            return false;
        struct u8_x32 digest = cx_digest(bytes);
        return u8_x32_equal(&digest, &asset->package_icon.digest);
    }
    case ASSET_READ_LOCAL: {
        struct slice now = {};
        struct file_error error = {};
        if (!path_canonical(asset->local.path, &now, &error) || path_order(now, asset->local.resolved) != 0)
            return false;
        struct u8_list bytes = {};
        if (!file_read(asset->local.resolved, &bytes, &error))
            return false;
        struct u8_x32 digest = cx_digest(bytes);
        return u8_x32_equal(&digest, &asset->local.digest);
    }
    }
    UNREACHABLE("asset read kind");
}

// cx.rs:121-123
struct u8_x32 cx_digest(struct u8_list bytes) {
    struct sha256 hash = sha256_start();
    sha256_add(&hash, text_of_bytes(bytes));
    return sha256_finish(&hash);
}

// cx.rs:127-149
bool lower_reads_reusable(const struct lower_reads *self, struct slice_option root,
                          const struct json *manifest) {
    if (components_census_env_enabled())
        return false;
    if (!icons_target_list_equal(self->targets, icons_targets(root, manifest)))
        return false;
    EACH (asset, self->assets) {
        if (!asset_read_matches(asset))
            return false;
    }
    return true;
}

// cx.rs:240-259
struct lower_cx lower_cx_from_options(struct lower_options options) {
    return (struct lower_cx){
        .shortcut_platform = options.shortcut_platform,
        .named_host = options.named_host,
        .hostless = options.hostless,
        .android_target = options.android_target,
        .ios_target = options.ios_target,
        .web_target = options.web_target,
        .reserve_literals = options.reserve_literals,
        .icon_paths =
            options.observe_icon_paths ? (struct slice_list_option){true} : (struct slice_list_option){},
        .reads = options.record_reads ? (struct lower_reads_option){true} : (struct lower_reads_option){},
        .declared_views = options.declared_views,
        .stop = options.stop,
        .keep_design_scan = options.keep_design_scan,
        .design_scan = options.offered_design_scan,
        .capture_framing_census = options.capture_framing_census,
        .in_canvas = options.in_canvas,
    };
}

// cx.rs:262-264
bool lower_cx_stops_at_retention(struct lower_cx *self) {
    return self->stop.some && self->stop.value == STOP_MODE_RETENTION_ONLY;
}

// cx.rs:267-272
bool lower_cx_stops_at_refusal(struct lower_cx *self) {
    return self->stop.some
           && (self->stop.value == STOP_MODE_BEFORE_VIEW || self->stop.value == STOP_MODE_FIRST_REFUSAL);
}

// cx.rs:275-277
bool lower_cx_stops_before_view(struct lower_cx *self) {
    return self->stop.some && self->stop.value == STOP_MODE_BEFORE_VIEW;
}

// cx.rs:280-293
struct lower_capture lower_cx_take_capture(struct lower_cx *self) {
    struct slice_list_option icon_paths = TAKE(&self->icon_paths);
    struct lower_reads_option reads = TAKE(&self->reads);
    struct retention_option retention = TAKE(&self->retention);
    struct design_scan_option design_scan = TAKE(&self->design_scan);
    struct framing_census_option framing_census = TAKE(&self->framing_census);
    return (struct lower_capture){
        .icon_paths = icon_paths.value,
        .reads = reads,
        .retention = retention,
        .synthetic_candidates = TAKE(&self->candidates),
        .rows = TAKE(&self->rows),
        .left = TAKE(&self->left),
        .design_scan = design_scan,
        .framing_census = framing_census,
        .delays = TAKE(&self->delays),
        .unnamed_calls = TAKE(&self->unnamed_calls),
    };
}

// cx.rs:305-335
bool style_validation_cache_check(struct style_validation_cache *self, enum generated_style_id row,
                                  const struct style_value *value, struct style_value_error *error) {
    if (!self->probe.some) {
        backdrop_link();
        env_link();
        css_link_wide();
        timeline_link();
        self->probe = (struct style_props_option){true, {}};
    }
    struct style_props *probe = &self->probe.value;
    if (value->kind == STYLE_VALUE_NUMBER) {
        struct generated_style_id_u64_pair key = {row, f64_bits(value->number)};
        if (!generated_style_id_u64_pair_set_has(self->numbers, key)) {
            if (!style_props_set_dynamic(probe, row, value, error))
                return false;
            generated_style_id_u64_pair_set_add(&self->numbers, key);
        }
    } else if (value->kind == STYLE_VALUE_TEXT) {
        struct slice_set *valid = generated_style_id_slice_set_map_entry(&self->strings, row, nullptr);
        if (!slice_set_has(*valid, value->text)) {
            if (!style_props_set_dynamic(probe, row, value, error))
                return false;
            slice_set_add(valid, value->text);
        }
    } else if (!style_props_set_dynamic(probe, row, value, error)) {
        return false;
    }
    return true;
}

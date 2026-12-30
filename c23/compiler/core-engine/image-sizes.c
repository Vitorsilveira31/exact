// engine/core-engine/src/image_sizes.rs
#include "core-engine.h"
#include "publisher.h"

struct image_update {
    struct slot_id slot;
    uint32_t node;
    uint32_t generation;
    struct f32_f32_pair_option dimensions;
};
LIST(image_update_list, struct image_update);

enum verdict core_engine_core_engine_apply_image_sizes(struct core_engine_core_engine *self,
                                                       uint64_t scene_session, uint64_t scene_revision,
                                                       uint32_t scene_generation,
                                                       struct image_size_list sizes,
                                                       bool check_primary_snapshot);

// Option<(f32, f32)> equality: two missing values are equal, two present values compare their parts.
static bool image_dimensions_equal(struct f32_f32_pair_option a, struct f32_f32_pair_option b) {
    if (!a.some || !b.some)
        return a.some == b.some;
    return a.value.first == b.value.first && a.value.second == b.value.second;
}

#if EXACT_NATIVE || CORE_ENGINE_DOCUMENT_READER
// image_sizes.rs:127-139
struct slice_option core_engine_core_engine_document_source(struct core_engine_core_engine *self,
                                                            struct slot_id slot) {
    if (!self->session.some)
        return (struct slice_option){};
    struct reader_projection reader = state_session_reader(&self->session.value);
    struct text_node_option row = reader_projection_get(&reader, slot);
    if (!row.some)
        return (struct slice_option){};
    struct set *columns = properties_properties_carried(&row.value.properties);
    if (!columns)
        return (struct slice_option){};
    const struct columns_value *current = columns->get(columns->self, GENERATED_PROP_ID_SRC);
    if (!current || current->kind != COLUMNS_VALUE_STR)
        return (struct slice_option){};
    struct slice text = {};
    struct core_fault error = {};
    if (!scene_delta_text_try_string(&current->str, &text, &error))
        return (struct slice_option){};
    return (struct slice_option){true, text};
}
#endif

#if EXACT_CANVAS_IMAGES
static struct slice image_sizes_identity_symbol(struct slice name) {
    return name;
}
#endif

// image_sizes.rs:383-404
bool core_engine_core_engine_image_source(struct core_engine_core_engine *self, const struct text_node *row,
                                          struct u32_slice_u32_x2_option_bool_tuple_option *out,
                                          struct slice *error) {
#if EXACT_CANVAS_IMAGES
    struct slice (*resolve)(struct slice) =
        self->view.sites.portable_symbols ? image_sizes_identity_symbol : symbols_apple_symbol_name;
#else
    (void)self;
    struct slice (*resolve)(struct slice) = symbols_apple_symbol_name;
#endif
    struct image_fields_option image = {};
    struct core_fault fault = {};
    if (!text_node_image(row, resolve, &image, &fault)) {
        struct builder b = {};
        core_fault_debug(&b, fault);
        *error = built(&b);
        return false;
    }
    if (!image.some) {
        *out = (struct u32_slice_u32_x2_option_bool_tuple_option){};
        return true;
    }
    enum image_loading loading = image_loading_read(properties_properties_carried(&row->properties));
    *out = (struct u32_slice_u32_x2_option_bool_tuple_option){
        true,
        {image_loading_kind(loading, image.value.kind), image.value.source, image.value.tint,
         loading == IMAGE_LOADING_LAZY},
    };
    return true;
}

// image_sizes.rs:506-533
void core_engine_core_engine_retire_image_sizes(struct core_engine_core_engine *self,
                                                const struct scene_revision *revision) {
    struct u32_u32_f32_f32_pair_pair_map *sizes = &self->host.image_intrinsics;
    if (!sizes->count)
        return;
    if (revision->header.whole != 0) {
#if EXACT_NATIVE
        const struct snapshot_snapshot *snapshot = producer_snapshot(&self->view.scene);
#else
        const struct snapshot_snapshot *snapshot = publisher_snapshot(&self->view.scene);
#endif
        struct u32_list gone = {};
        EACH (entry, *sizes) {
            const struct scene_item *row = snapshot_snapshot_item(snapshot, entry->key);
            if (!row || row->node.generation != entry->value.first)
                PUSH(&gone, entry->key);
        }
        EACH (id, gone)
            u32_u32_f32_f32_pair_pair_map_remove(sizes, *id, nullptr);
        return;
    }
    EACH (removal, revision->removals) {
        if (removal->table == SCENE_TABLE_NODE)
            u32_u32_f32_f32_pair_pair_map_remove(sizes, (uint32_t)removal->key, nullptr);
    }
    EACH (node, revision->nodes) {
        struct u32_f32_f32_pair_pair *known = u32_u32_f32_f32_pair_pair_map_get(*sizes, node->node);
        if (known && known->first != node->generation)
            u32_u32_f32_f32_pair_pair_map_remove(sizes, node->node, nullptr);
    }
}

// image_sizes.rs:536-545
enum verdict core_engine_core_engine_image_sizes(struct core_engine_core_engine *self,
                                                 struct image_size_list sizes) {
#if EXACT_NATIVE
    struct scene_header header = producer_snapshot(&self->view.scene)->header;
#else
    struct scene_header header = publisher_snapshot(&self->view.scene)->header;
#endif
    return core_engine_core_engine_apply_image_sizes(self, header.session, header.revision, header.generation,
                                                     sizes, true);
}

// image_sizes.rs:622-783
enum verdict core_engine_core_engine_apply_image_sizes(struct core_engine_core_engine *self,
                                                       uint64_t scene_session, uint64_t scene_revision,
                                                       uint32_t scene_generation,
                                                       struct image_size_list sizes,
                                                       bool check_primary_snapshot) {
    if (!sizes.count)
        return VERDICT_IDLE;
#if EXACT_NATIVE
    if (scene_session != producer_session(&self->view.scene))
#else
    if (scene_session != self->view.scene.session)
#endif
        return VERDICT_WRONG_SESSION;
    struct image_update_list updates = {};
    bool any_live = false;
    if (!self->session.some)
        return VERDICT_ENDED;
    struct state_session *session = &self->session.value;
    struct core_plan_paint_reader style_reader = state_session_style_reader(session);
    const struct core_session *core = state_session_core(session);
    struct reader_projection reader = core_session_reader(core_plan_paint_reader_deref(&style_reader));
#if EXACT_NATIVE
    const struct snapshot_snapshot *snapshot = producer_snapshot(&self->view.scene);
#else
    const struct snapshot_snapshot *snapshot = publisher_snapshot(&self->view.scene);
#endif
    EACH (size, sizes) {
        if (size->session != scene_session)
            return VERDICT_WRONG_SESSION;
        struct f32_f32_pair_option dimensions = {};
        bool no_size = size->width == 0.f && size->height == 0.f
                       && (!size->source.length || self->host.native_button_sizing);
        if (!no_size) {
            bool sized = size->source.length && isfinite(size->width) && isfinite(size->height)
                         && size->width > 0.f && size->height > 0.f;
            if (!sized)
                return VERDICT_APP_REFUSED;
            dimensions = (struct f32_f32_pair_option){true, {size->width, size->height}};
        }
        if (scene_revision == 0 || size->revision == 0 || size->revision > scene_revision)
            continue;
        if (check_primary_snapshot) {
            const struct scene_item *item = snapshot_snapshot_item(snapshot, size->node);
            if (!item || item->node.generation != size->generation)
                continue;
        }
        struct slot_id_option slot = node_numbers_resolve(&self->view.numbers, &reader, size->node);
        if (!slot.some)
            continue;
        struct text_node_option row = reader_projection_get(&reader, slot.value);
        if (!row.some)
            continue;
        // SELECT is u32::MAX in this program, so the list generation of a window row counts.
        struct u32_option list_generation = core_plan_paint_reader_list_generation(&style_reader, slot.value);
        uint32_t live_generation = list_generation.some ? list_generation.value : row.value.mount_generation;
        if (live_generation != size->generation)
            continue;
        struct scene_kind_sites_site_pair_option site =
            publication_sites_site(&self->view.sites, core, slot.value);
        if (!site.some || site.value.second.node_type != GENERATED_NODE_TYPE_IMAGE)
            continue;
        // An error or no image gives the default tuple of unwrap_or_default; the output of an error is not read.
        struct u32_slice_u32_x2_option_bool_tuple_option image = {};
        struct slice image_error = {};
        struct u32_slice_u32_x2_option_bool_tuple image_row = {};
        if (core_engine_core_engine_image_source(self, &row.value, &image, &image_error) && image.some)
            image_row = image.value;
        uint32_t kind = image_row.first;
        struct slice current_source = image_row.second;
        if (!slice_equal(current_source, size->source))
            continue;
        any_live = true;
        if (!dimensions.some) {
            bool caption = kind == 2 && publication_sites_button_caption(&self->view.sites, core, &row.value);
            if (current_source.length && !caption)
                return VERDICT_APP_REFUSED;
#if EXACT_HOST_APPKIT && (!EXACT_CORE_PRODUCT || EXACT_CANVAS_IMAGES)
            if (self->host.native_button_sizing && caption) {
                // Only layout keeps the zero pair. No entry there means
                // the cell has yet to report its first measurement.
                struct layout_driver *driver = core_session_layout_driver(core);
                if (!(driver && driver->button_symbol_missing(driver->self, slot.value))) {
                    struct image_update update = {slot.value, size->node, size->generation,
                                                  (struct f32_f32_pair_option){true, {0.f, 0.f}}};
                    PUSH(&updates, update);
                }
                continue;
            }
#endif
        }
        struct u32_f32_f32_pair_pair *known =
            u32_u32_f32_f32_pair_pair_map_get(self->host.image_intrinsics, size->node);
        struct f32_f32_pair_option existing = {};
        if (known && known->first == size->generation)
            existing = (struct f32_f32_pair_option){true, known->second};
        if (!image_dimensions_equal(existing, dimensions)) {
            struct image_update update = {slot.value, size->node, size->generation, dimensions};
            PUSH(&updates, update);
        }
    }
    if (!any_live)
        return VERDICT_DROPPED;
    struct image_update *first = FIRST(updates);
    if (!first)
        return VERDICT_IDLE;
    uint32_t first_node = first->node;
    uint32_t first_generation = first->generation;
    struct slot_id_f32_f32_pair_option_pair_list intrinsic = {};
    EACH (update, updates) {
        struct slot_id_f32_f32_pair_option_pair pair = {update->slot, update->dimensions};
        PUSH(&intrinsic, pair);
    }
    struct core_verdict verdict = {};
    if (!state_session_set_intrinsic_sizes(session, intrinsic, &verdict))
        return VERDICT_APP_REFUSED;
    EACH (update, updates) {
        struct f32_f32_pair_option dimensions = update->dimensions;
#if EXACT_HOST_APPKIT && (!EXACT_CORE_PRODUCT || EXACT_CANVAS_IMAGES)
        if (dimensions.some && dimensions.value.first == 0.f && dimensions.value.second == 0.f)
            dimensions = (struct f32_f32_pair_option){};
#endif
        if (dimensions.some) {
            struct u32_f32_f32_pair_pair entry = {update->generation, dimensions.value};
            u32_u32_f32_f32_pair_pair_map_put(&self->host.image_intrinsics, update->node, entry);
        } else {
            u32_u32_f32_f32_pair_pair_map_remove(&self->host.image_intrinsics, update->node, nullptr);
        }
    }
    host_publication_changed(&self->view.status, false);
    struct scene_observation record = {
        .session = scene_session,
        .revision = scene_revision,
        .generation = scene_generation,
        .node = first_node,
        .node_generation = first_generation,
        .kind = (uint32_t)SCENE_OBSERVED_VALUE + 1,
        .phase = SCENE_PHASE_COMPLETED,
        .value_count = 0,
    };
    struct api_cause cause = {
        .kind = API_CAUSE_EVENT,
        .event = {.kind = API_EVENT_OBSERVED, .observed = {.record = record, .value = {}}},
    };
    core_engine_core_engine_record(self, cause, VERDICT_ACCEPTED, (struct api_write_list){});
    return VERDICT_ACCEPTED;
}

// image_sizes.rs:833-835
struct u32_option core_engine_core_engine_node_generation(struct core_engine_core_engine *self,
                                                          uint32_t node) {
    struct state_session_ref_slot_id_pair_option mounted = core_engine_core_engine_mounted_node(self, node);
    if (!mounted.some)
        return (struct u32_option){};
    return core_engine_core_engine_slot_generation(self, mounted.value.second);
}

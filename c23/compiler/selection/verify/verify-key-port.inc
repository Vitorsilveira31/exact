// Port of session/verify/src/key.rs and canonical.rs (LLP 1196 D1a).
// Include after verify_observed is declared.

static struct slice verify_key_role_text(struct scene_role_option role, uint8_t kind, bool image) {
    if (!role.some || role.value == SCENE_ROLE_NONE) {
        switch (kind) {
        case SCENE_KIND_DATE: return TEXT("date");
        case SCENE_KIND_TIME: return TEXT("time");
        case SCENE_KIND_DATE_TIME_LOCAL: return TEXT("datetimelocal");
        default: break;
        }
    }
    return !role.some && image ? TEXT("image") : verify_role_text(role);
}

static void verify_key_append_image_box(struct builder *text, bool image,
                                        float x, float y, float width, float height) {
    if (image)
        put_format(text, "image box {} {} {} {}\n", x, y, width, height);
}

// Use only with the node-ID set obtained from the engine's image_nodes() equivalent.
// Never derive `image` from role, scene kind, or authored plan node type here.
static bool verify_key_image_node(const struct u32_list *image_nodes, uint32_t node) {
    if (!image_nodes)
        return false;
    for (uint32_t i = 0; i < image_nodes->count; i++)
        if (image_nodes->at[i] == node)
            return true;
    return false;
}

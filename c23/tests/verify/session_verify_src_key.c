// Port of the key-role cases in session/verify/src/key_tests.rs.

static bool session_verify_src_key_role_is(struct scene_role_option role, uint8_t kind,
                                           const char *expected) {
    return slice_is(verify_key_role_text(role, kind, false), expected);
}

bool verify_test_session_verify_src_key(void) {
    struct scene_role_option absent = {};
    struct scene_role_option none = {.some = true, .value = SCENE_ROLE_NONE};
    struct builder box = {};

    verify_key_append_image_box(&box, true, 1, 2, 24, 16);
    if (!slice_is(built(&box), "image box 1 2 24 16\n"))
        return false;

    if (!session_verify_src_key_role_is(absent, SCENE_KIND_DATE, "date")
        || !session_verify_src_key_role_is(none, SCENE_KIND_TIME, "time")
        || !session_verify_src_key_role_is(none, SCENE_KIND_DATE_TIME_LOCAL, "datetimelocal")
        || !session_verify_src_key_role_is(none, SCENE_KIND_BUTTON, "none"))
        return false;
#if EXACT_CANVAS_IMAGES
    if (!slice_is(verify_key_role_text(absent, SCENE_KIND_IMAGE, true), "image")
        || !slice_is(verify_key_role_text(none, SCENE_KIND_IMAGE, true), "none"))
        return false;
#endif
    return true;
}

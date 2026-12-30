// exact-scene/out/scene-images-typography.rs
#include "../scene.h"

// scene-images-typography.rs:5961-5961
const enum scene_table SCENE_TEXT_TABLE = SCENE_TABLE_TEXT;

// scene-images-typography.rs:5977-5977
const enum scene_table SCENE_LABEL_TABLE = SCENE_TABLE_LABEL;

// scene-images-typography.rs:5993-5993
const enum scene_table SCENE_AUTHORED_TABLE = SCENE_TABLE_AUTHORED;

// scene-images-typography.rs:6009-6009
const enum scene_table SCENE_FONT_TABLE = SCENE_TABLE_FONT;

// scene-images-typography.rs:6025-6025
const enum scene_table SLOP_TABLE = SCENE_TABLE_SLOP;

// scene-images-typography.rs:6041-6041
const enum scene_table SCENE_ENTRY_TABLE = SCENE_TABLE_ENTRY;

// scene-images-typography.rs:6053-6055
bool scene_entry_validate(const struct scene_entry *self, struct slice *error) {
    if (self->presentation > 4) {
        *error = TEXT("Entry.presentation outside 0..=4; publish a valid value");
        return false;
    }
    if (self->column > 3) {
        *error = TEXT("Entry.column outside 0..=3; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6059-6059
const enum scene_table SCENE_SITE_TABLE = SCENE_TABLE_SITE;

// scene-images-typography.rs:6075-6075
const enum scene_table SCENE_PAINT_TABLE = SCENE_TABLE_PAINT;

// scene-images-typography.rs:6091-6091
const enum scene_table SCENE_PAINT_ORDER_TABLE = SCENE_TABLE_PAINT_ORDER;

// scene-images-typography.rs:6107-6107
const enum scene_table TEXT_COLOUR_TABLE = SCENE_TABLE_TEXT_COLOUR;

// scene-images-typography.rs:6123-6123
const enum scene_table CLIP_RECT_TABLE = SCENE_TABLE_CLIP_RECT;

// scene-images-typography.rs:6139-6139
const enum scene_table HEADING_TABLE = SCENE_TABLE_HEADING;

// scene-images-typography.rs:6151-6152
bool heading_validate(struct heading self, struct slice *error) {
    if (self.level < 1 || self.level > 6) {
        *error = TEXT("Heading.level outside 1..=6; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6156-6156
const enum scene_table SCENE_TEXT_STYLE_TABLE = SCENE_TABLE_TEXT_STYLE;

// scene-images-typography.rs:6168-6181
bool scene_text_style_validate(const struct scene_text_style *self, struct slice *error) {
    if (self->weight > 1000) {
        *error = TEXT("TextStyle.weight outside 0..=1000; publish a valid value");
        return false;
    }
    if (self->alignment > 5) {
        *error = TEXT("TextStyle.alignment outside 0..=5; publish a valid value");
        return false;
    }
    if (self->own_weight > 1) {
        *error = TEXT("TextStyle.own_weight outside 0..=1; publish a valid value");
        return false;
    }
    if (self->line_height_set > 1) {
        *error = TEXT("TextStyle.line_height_set outside 0..=1; publish a valid value");
        return false;
    }
    if (self->overflow > 2) {
        *error = TEXT("TextStyle.overflow outside 0..=2; publish a valid value");
        return false;
    }
    if (self->whitespace > 4) {
        *error = TEXT("TextStyle.whitespace outside 0..=4; publish a valid value");
        return false;
    }
    if (self->slant > 1) {
        *error = TEXT("TextStyle.slant outside 0..=1; publish a valid value");
        return false;
    }
    if (self->numeric > 1) {
        *error = TEXT("TextStyle.numeric outside 0..=1; publish a valid value");
        return false;
    }
    if (self->decoration > 3) {
        *error = TEXT("TextStyle.decoration outside 0..=3; publish a valid value");
        return false;
    }
    if (self->direction > 2) {
        *error = TEXT("TextStyle.direction outside 0..=2; publish a valid value");
        return false;
    }
    if (self->hyphens > 2) {
        *error = TEXT("TextStyle.hyphens outside 0..=2; publish a valid value");
        return false;
    }
    if (self->trim > 3) {
        *error = TEXT("TextStyle.trim outside 0..=3; publish a valid value");
        return false;
    }
    if (self->edge > 6) {
        *error = TEXT("TextStyle.edge outside 0..=6; publish a valid value");
        return false;
    }
    return true;
}

#if EXACT_CANVAS_IMAGES
// scene-images-typography.rs:6185-6185
const enum scene_table IMAGE_SOURCE_TABLE = SCENE_TABLE_IMAGE_SOURCE;

// scene-images-typography.rs:6197-6198
bool image_source_validate(struct image_source self, struct slice *error) {
    if (self.kind > 3) {
        *error = TEXT("ImageSource.kind outside 0..=3; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6202-6202
const enum scene_table IMAGE_STYLE_TABLE = SCENE_TABLE_IMAGE_STYLE;

// scene-images-typography.rs:6214-6223
bool image_style_validate(const struct image_style *self, struct slice *error) {
    if (self->fit > 5) {
        *error = TEXT("ImageStyle.fit outside 0..=5; publish a valid value");
        return false;
    }
    if (self->extend > 15) {
        *error = TEXT("ImageStyle.extend outside 0..=15; publish a valid value");
        return false;
    }
    if (self->tint > 1) {
        *error = TEXT("ImageStyle.tint outside 0..=1; publish a valid value");
        return false;
    }
    if (self->symbol_ink > 255) {
        *error = TEXT("ImageStyle.symbol_ink outside 0..=255; publish a valid value");
        return false;
    }
    if (self->symbol_rendering > 3) {
        *error = TEXT("ImageStyle.symbol_rendering outside 0..=3; publish a valid value");
        return false;
    }
    if (self->palette_count > 3) {
        *error = TEXT("ImageStyle.palette_count outside 0..=3; publish a valid value");
        return false;
    }
    if (self->palette_1_role > 44) {
        *error = TEXT("ImageStyle.palette_1_role outside 0..=44; publish a valid value");
        return false;
    }
    if (self->palette_2_role > 44) {
        *error = TEXT("ImageStyle.palette_2_role outside 0..=44; publish a valid value");
        return false;
    }
    if (self->palette_3_role > 44) {
        *error = TEXT("ImageStyle.palette_3_role outside 0..=44; publish a valid value");
        return false;
    }
    return true;
}
#endif

#if EXACT_NATIVE
// scene-images-typography.rs:6227-6227
const enum scene_table FIELD_HINTS_TABLE = SCENE_TABLE_FIELD_HINTS;

// scene-images-typography.rs:6239-6253
bool field_hints_validate(const struct field_hints *self, struct slice *error) {
    if (self->capitalization > 3) {
        *error = TEXT("FieldHints.capitalization outside 0..=3; publish a valid value");
        return false;
    }
    if (self->keyboard > 7) {
        *error = TEXT("FieldHints.keyboard outside 0..=7; publish a valid value");
        return false;
    }
    if (self->returnkey > 5) {
        *error = TEXT("FieldHints.returnkey outside 0..=5; publish a valid value");
        return false;
    }
    if (self->content > 38) {
        *error = TEXT("FieldHints.content outside 0..=38; publish a valid value");
        return false;
    }
    if (self->correction_off > 1) {
        *error = TEXT("FieldHints.correction_off outside 0..=1; publish a valid value");
        return false;
    }
    if (self->spelling_off > 1) {
        *error = TEXT("FieldHints.spelling_off outside 0..=1; publish a valid value");
        return false;
    }
    if (self->multiple > 1) {
        *error = TEXT("FieldHints.multiple outside 0..=1; publish a valid value");
        return false;
    }
    if (self->markdown > 6) {
        *error = TEXT("FieldHints.markdown outside 0..=6; publish a valid value");
        return false;
    }
    if (self->editor_events > 15) {
        *error = TEXT("FieldHints.editor_events outside 0..=15; publish a valid value");
        return false;
    }
    if (self->content_sizing > 1) {
        *error = TEXT("FieldHints.content_sizing outside 0..=1; publish a valid value");
        return false;
    }
    if (self->substitutions_off > 15) {
        *error = TEXT("FieldHints.substitutions_off outside 0..=15; publish a valid value");
        return false;
    }
    if (self->search > 1) {
        *error = TEXT("FieldHints.search outside 0..=1; publish a valid value");
        return false;
    }
    if (self->secure > 1) {
        *error = TEXT("FieldHints.secure outside 0..=1; publish a valid value");
        return false;
    }
    if (self->coloured > 1) {
        *error = TEXT("FieldHints.coloured outside 0..=1; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6257-6257
const enum scene_table SCENE_DIALOG_TABLE = SCENE_TABLE_DIALOG;

// scene-images-typography.rs:6269-6274
bool scene_dialog_validate(const struct scene_dialog *self, struct slice *error) {
    if (self->kind > 3) {
        *error = TEXT("Dialog.kind outside 0..=3; publish a valid value");
        return false;
    }
    if (self->commanded > 1) {
        *error = TEXT("Dialog.commanded outside 0..=1; publish a valid value");
        return false;
    }
    if (self->closedby > 2) {
        *error = TEXT("Dialog.closedby outside 0..=2; publish a valid value");
        return false;
    }
    if (self->has_detents > 1) {
        *error = TEXT("Dialog.has_detents outside 0..=1; publish a valid value");
        return false;
    }
    if (self->grabber > 2) {
        *error = TEXT("Dialog.grabber outside 0..=2; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6278-6278
const enum scene_table DIALOG_PART_TABLE = SCENE_TABLE_DIALOG_PART;

// scene-images-typography.rs:6290-6293
bool dialog_part_validate(struct dialog_part self, struct slice *error) {
    if (self.part < 1 || self.part > 5) {
        *error = TEXT("DialogPart.part outside 1..=5; publish a valid value");
        return false;
    }
    if (self.style > 2) {
        *error = TEXT("DialogPart.style outside 0..=2; publish a valid value");
        return false;
    }
    if (self.preferred > 1) {
        *error = TEXT("DialogPart.preferred outside 0..=1; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6297-6297
const enum scene_table SCENE_INVOCATION_TABLE = SCENE_TABLE_INVOCATION;

// scene-images-typography.rs:6309-6311
bool scene_invocation_validate(struct scene_invocation self, struct slice *error) {
    if (self.command < 1 || self.command > 6) {
        *error = TEXT("Invocation.command outside 1..=6; publish a valid value");
        return false;
    }
    if (self.menu_order > 2) {
        *error = TEXT("Invocation.menu_order outside 0..=2; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6315-6315
const enum scene_table SCENE_EFFECT_TABLE = SCENE_TABLE_EFFECT;

// scene-images-typography.rs:6327-6329
bool scene_effect_validate(struct scene_effect self, struct slice *error) {
    if (self.interactive > 1) {
        *error = TEXT("Effect.interactive outside 0..=1; publish a valid value");
        return false;
    }
    if (self.disabled_styled > 1) {
        *error = TEXT("Effect.disabled_styled outside 0..=1; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6333-6333
const enum scene_table SNAP_PORT_TABLE = SCENE_TABLE_SNAP_PORT;

// scene-images-typography.rs:6345-6347
bool snap_port_validate(struct snap_port self, struct slice *error) {
    if (self.axes < 1 || self.axes > 3) {
        *error = TEXT("SnapPort.axes outside 1..=3; publish a valid value");
        return false;
    }
    if (self.mandatory > 1) {
        *error = TEXT("SnapPort.mandatory outside 0..=1; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6351-6351
const enum scene_table SNAP_AREA_TABLE = SCENE_TABLE_SNAP_AREA;

// scene-images-typography.rs:6363-6366
bool snap_area_validate(const struct snap_area *self, struct slice *error) {
    if (self->stop_always > 1) {
        *error = TEXT("SnapArea.stop_always outside 0..=1; publish a valid value");
        return false;
    }
    if (self->x_align > 3) {
        *error = TEXT("SnapArea.x_align outside 0..=3; publish a valid value");
        return false;
    }
    if (self->y_align > 3) {
        *error = TEXT("SnapArea.y_align outside 0..=3; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6370-6370
const enum scene_table SCENE_HREF_TABLE = SCENE_TABLE_HREF;

// scene-images-typography.rs:6382-6384
bool scene_href_validate(struct scene_href self, struct slice *error) {
    if (self.external > 1) {
        *error = TEXT("Href.external outside 0..=1; publish a valid value");
        return false;
    }
    if (self.springload > 1) {
        *error = TEXT("Href.springload outside 0..=1; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6388-6388
const enum scene_table GESTURE_TABLE = SCENE_TABLE_GESTURE;

// scene-images-typography.rs:6404-6404
const enum scene_table REORDER_TABLE = SCENE_TABLE_REORDER;

// scene-images-typography.rs:6416-6417
bool reorder_validate(const struct reorder *self, struct slice *error) {
    if (self->role > 2) {
        *error = TEXT("Reorder.role outside 0..=2; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6421-6421
const enum scene_table CHROME_TABLE = SCENE_TABLE_CHROME;

// scene-images-typography.rs:6433-6439
bool chrome_validate(const struct chrome *self, struct slice *error) {
    if (self->bar > 2) {
        *error = TEXT("Chrome.bar outside 0..=2; publish a valid value");
        return false;
    }
    if (self->mode > 4) {
        *error = TEXT("Chrome.mode outside 0..=4; publish a valid value");
        return false;
    }
    if (self->title_mode > 2) {
        *error = TEXT("Chrome.title_mode outside 0..=2; publish a valid value");
        return false;
    }
    if (self->title_weight > 1000) {
        *error = TEXT("Chrome.title_weight outside 0..=1000; publish a valid value");
        return false;
    }
    if (self->implicit_backgrounds > 3) {
        *error = TEXT("Chrome.implicit_backgrounds outside 0..=3; publish a valid value");
        return false;
    }
    if (self->sheet_grabber > 2) {
        *error = TEXT("Chrome.sheet_grabber outside 0..=2; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6443-6443
const enum scene_table CHROME_ITEM_TABLE = SCENE_TABLE_CHROME_ITEM;

// scene-images-typography.rs:6459-6459
const enum scene_table VIEWPORT_FIT_TABLE = SCENE_TABLE_VIEWPORT_FIT;

// scene-images-typography.rs:6471-6472
bool viewport_fit_validate(struct viewport_fit self, struct slice *error) {
    if (self.cover > 1) {
        *error = TEXT("ViewportFit.cover outside 0..=1; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6476-6476
const enum scene_table SCENE_COVERED_TABLE = SCENE_TABLE_COVERED;

// scene-images-typography.rs:6488-6489
bool scene_covered_validate(struct scene_covered self, struct slice *error) {
    if (self.whole > 1) {
        *error = TEXT("Covered.whole outside 0..=1; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6493-6493
const enum scene_table VIDEO_MEDIA_TABLE = SCENE_TABLE_VIDEO_MEDIA;

// scene-images-typography.rs:6505-6509
bool video_media_validate(struct video_media self, struct slice *error) {
    if (self.fit > 5) {
        *error = TEXT("VideoMedia.fit outside 0..=5; publish a valid value");
        return false;
    }
    if (!(self.volume >= 0.0 && self.volume <= 1.0)) {
        *error = TEXT("VideoMedia.volume outside 0.0..=1.0; publish a valid value");
        return false;
    }
    if (!(self.rate >= 0.25 && self.rate <= 4.0)) {
        *error = TEXT("VideoMedia.rate outside 0.25..=4.0; publish a valid value");
        return false;
    }
    if (!isfinite(self.position)) {
        *error = TEXT("VideoMedia.position must be finite; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6513-6513
const enum scene_table NATIVE_VIEW_DATA_TABLE = SCENE_TABLE_NATIVE_VIEW_DATA;

// scene-images-typography.rs:6529-6529
const enum scene_table SCENE_MATERIAL_TABLE = SCENE_TABLE_MATERIAL;

// scene-images-typography.rs:6541-6546
bool scene_material_validate(const struct scene_material *self, struct slice *error) {
    if (self->material > 37) {
        *error = TEXT("Material.material outside 0..=37; publish a valid value");
        return false;
    }
    if (self->group > 2) {
        *error = TEXT("Material.group outside 0..=2; publish a valid value");
        return false;
    }
    if (self->interactive > 2) {
        *error = TEXT("Material.interactive outside 0..=2; publish a valid value");
        return false;
    }
    if (self->tinted > 1) {
        *error = TEXT("Material.tinted outside 0..=1; publish a valid value");
        return false;
    }
    if (!isfinite(self->blur_radius) || self->blur_radius < 0.0) {
        *error = TEXT("Material.blur_radius must be finite and non-negative; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6550-6550
const enum scene_table TAB_BAR_TABLE = SCENE_TABLE_TAB_BAR;

// scene-images-typography.rs:6562-6565
bool tab_bar_validate(struct tab_bar self, struct slice *error) {
    if (self.hidden > 1) {
        *error = TEXT("TabBar.hidden outside 0..=1; publish a valid value");
        return false;
    }
    if (self.minimize > 3) {
        *error = TEXT("TabBar.minimize outside 0..=3; publish a valid value");
        return false;
    }
    if (self.adaptive > 1) {
        *error = TEXT("TabBar.adaptive outside 0..=1; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6569-6569
const enum scene_table TAB_BAR_ACCESSORY_TABLE = SCENE_TABLE_TAB_BAR_ACCESSORY;

// scene-images-typography.rs:6585-6585
const enum scene_table TAB_BAR_ITEM_TABLE = SCENE_TABLE_TAB_BAR_ITEM;

// scene-images-typography.rs:6601-6601
const enum scene_table SCENE_BOX_SHADOW_TABLE = SCENE_TABLE_BOX_SHADOW;

// scene-images-typography.rs:6617-6617
const enum scene_table TRANSFORM_TABLE = SCENE_TABLE_TRANSFORM;

// scene-images-typography.rs:6633-6633
const enum scene_table MENU_COMMAND_TABLE = SCENE_TABLE_MENU_COMMAND;

// scene-images-typography.rs:6649-6649
const enum scene_table FORM_CONTROL_TABLE = SCENE_TABLE_FORM_CONTROL;
#endif

#if EXACT_NATIVE || EXACT_SHORTCUTS
// scene-images-typography.rs:6665-6665
const enum scene_table SHORTCUT_TABLE = SCENE_TABLE_SHORTCUT;
#endif

#if EXACT_NATIVE
// scene-images-typography.rs:6681-6681
const enum scene_table CONTEXT_MENU_TABLE = SCENE_TABLE_CONTEXT_MENU;

// scene-images-typography.rs:6693-6694
bool context_menu_validate(struct context_menu self, struct slice *error) {
    if (self.menu_order > 2) {
        *error = TEXT("ContextMenu.menu_order outside 0..=2; publish a valid value");
        return false;
    }
    return true;
}
#endif

#if EXACT_VECTORS
// scene-images-typography.rs:6698-6698
const enum scene_table VECTOR_PAINT_TABLE = SCENE_TABLE_VECTOR_PAINT;
#endif

// scene-images-typography.rs:6714-6714
const enum scene_table SCROLL_EXTENT_TABLE = SCENE_TABLE_SCROLL_EXTENT;

// scene-images-typography.rs:6726-6728
bool scroll_extent_validate(struct scroll_extent self, struct slice *error) {
    if (self.keyboard_dismissal > 4) {
        *error = TEXT("ScrollExtent.keyboard_dismissal outside 0..=4; publish a valid value");
        return false;
    }
    if (self.report_axis > 2) {
        *error = TEXT("ScrollExtent.report_axis outside 0..=2; publish a valid value");
        return false;
    }
    return true;
}

#if EXACT_NATIVE
// scene-images-typography.rs:6732-6732
const enum scene_table FIELD_INSETS_TABLE = SCENE_TABLE_FIELD_INSETS;

// scene-images-typography.rs:6748-6748
const enum scene_table WEB_VIEW_SOURCE_TABLE = SCENE_TABLE_WEB_VIEW_SOURCE;
#endif

#if EXACT_NATIVE || EXACT_ADVISORY
// scene-images-typography.rs:6764-6764
const enum scene_table ADVISORY_TITLE_TABLE = SCENE_TABLE_ADVISORY_TITLE;
#endif

#if EXACT_NATIVE
// scene-images-typography.rs:6780-6780
const enum scene_table POINTER_TARGET_TABLE = SCENE_TABLE_POINTER_TARGET;

// scene-images-typography.rs:6792-6797
bool pointer_target_validate(const struct pointer_target *self, struct slice *error) {
    if (self->down > 1) {
        *error = TEXT("PointerTarget.down outside 0..=1; publish a valid value");
        return false;
    }
    if (self->motion > 1) {
        *error = TEXT("PointerTarget.motion outside 0..=1; publish a valid value");
        return false;
    }
    if (self->up > 3) {
        *error = TEXT("PointerTarget.up outside 0..=3; publish a valid value");
        return false;
    }
    if (self->wheel > 2) {
        *error = TEXT("PointerTarget.wheel outside 0..=2; publish a valid value");
        return false;
    }
    if (self->history > 3) {
        *error = TEXT("PointerTarget.history outside 0..=3; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6801-6801
const enum scene_table SCENE_DRAG_OFFER_TABLE = SCENE_TABLE_DRAG_OFFER;

// scene-images-typography.rs:6813-6819
bool scene_drag_offer_validate(const struct scene_drag_offer *self, struct slice *error) {
    if (self->has_pictures > 1) {
        *error = TEXT("DragOffer.has_pictures outside 0..=1; publish a valid value");
        return false;
    }
    if (self->drag_start > 1) {
        *error = TEXT("DragOffer.drag_start outside 0..=1; publish a valid value");
        return false;
    }
    if (self->drag_end > 1) {
        *error = TEXT("DragOffer.drag_end outside 0..=1; publish a valid value");
        return false;
    }
    if (self->lift_shape > 1) {
        *error = TEXT("DragOffer.lift_shape outside 0..=1; publish a valid value");
        return false;
    }
    if (!isfinite(self->lift_radius) || self->lift_radius < 0.0) {
        *error = TEXT("DragOffer.lift_radius must be finite and non-negative; publish a valid value");
        return false;
    }
    if (self->lift_ground > 5) {
        *error = TEXT("DragOffer.lift_ground outside 0..=5; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6823-6823
const enum scene_table DROP_TARGET_TABLE = SCENE_TABLE_DROP_TARGET;

// scene-images-typography.rs:6835-6838
bool drop_target_validate(struct drop_target self, struct slice *error) {
    if (self.drag_enter > 1) {
        *error = TEXT("DropTarget.drag_enter outside 0..=1; publish a valid value");
        return false;
    }
    if (self.drag_over > 1) {
        *error = TEXT("DropTarget.drag_over outside 0..=1; publish a valid value");
        return false;
    }
    if (self.drag_leave > 1) {
        *error = TEXT("DropTarget.drag_leave outside 0..=1; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6842-6842
const enum scene_table PRESS_CUE_TABLE = SCENE_TABLE_PRESS_CUE;

// scene-images-typography.rs:6854-6855
bool press_cue_validate(struct press_cue self, struct slice *error) {
    if (self.cue < 1 || self.cue > 7) {
        *error = TEXT("PressCue.cue outside 1..=7; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6859-6859
const enum scene_table FOREGROUND_BLUR_TABLE = SCENE_TABLE_FOREGROUND_BLUR;

// scene-images-typography.rs:6875-6875
const enum scene_table SCROLL_EDGE_TABLE = SCENE_TABLE_SCROLL_EDGE;

// scene-images-typography.rs:6887-6891
bool scroll_edge_validate(struct scroll_edge self, struct slice *error) {
    if (self.effect > 3) {
        *error = TEXT("ScrollEdge.effect outside 0..=3; publish a valid value");
        return false;
    }
    if (self.soft > 63) {
        *error = TEXT("ScrollEdge.soft outside 0..=63; publish a valid value");
        return false;
    }
    if (self.hard > 63) {
        *error = TEXT("ScrollEdge.hard outside 0..=63; publish a valid value");
        return false;
    }
    if (self.hidden > 63) {
        *error = TEXT("ScrollEdge.hidden outside 0..=63; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6895-6895
const enum scene_table SCENE_REFRESH_TABLE = SCENE_TABLE_REFRESH;

// scene-images-typography.rs:6907-6908
bool scene_refresh_validate(struct scene_refresh self, struct slice *error) {
    if (self.flags > 3) {
        *error = TEXT("Refresh.flags outside 0..=3; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6912-6912
const enum scene_table PRESS_FEEDBACK_TABLE = SCENE_TABLE_PRESS_FEEDBACK;

// scene-images-typography.rs:6924-6927
bool press_feedback_validate(struct press_feedback self, struct slice *error) {
    if (!(self.opacity >= 0.0 && self.opacity <= 1.0)) {
        *error = TEXT("PressFeedback.opacity outside 0.0..=1.0; publish a valid value");
        return false;
    }
    if (!isfinite(self.scale) || self.scale < 0.0) {
        *error = TEXT("PressFeedback.scale must be finite and non-negative; publish a valid value");
        return false;
    }
    if (self.flags > 65535) {
        *error = TEXT("PressFeedback.flags outside 0..=65535; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6931-6931
const enum scene_table KEYFRAME_ANIM_TABLE = SCENE_TABLE_KEYFRAME_ANIM;

// scene-images-typography.rs:6943-6944
bool keyframe_anim_validate(struct keyframe_anim self, struct slice *error) {
    if (self.flags > 3) {
        *error = TEXT("KeyframeAnim.flags outside 0..=3; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6945-6945
bool keyframe_anim_validate_text(struct keyframe_anim self, struct slice text, struct slice *error) {
    struct wire_motion wire = {};
    struct slice decode_error = {};
    if (!motion_decode_base64_wire(text, &wire, &decode_error)) {
        *error = format("KeyframeAnim.wire invalid: {}; publish a valid EXKA payload", decode_error);
        return false;
    }
    bool has_enter = (self.flags & HAS_ENTER) != 0;
    bool has_exit = (self.flags & HAS_EXIT) != 0;
    if (has_enter != (wire.enter.count != 0) || has_exit != (wire.exit.count != 0)) {
        *error = TEXT("KeyframeAnim.flags disagree with EXKA enter/exit counts; publish consistent flags");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6948-6948
const enum scene_table LINEAR_GRADIENT_TABLE = SCENE_TABLE_LINEAR_GRADIENT;

// scene-images-typography.rs:6960-6962
bool linear_gradient_validate(const struct linear_gradient *self, struct slice *error) {
#if EXACT_BACKGROUND_LAYERS
    if (self->radial > 15) {
        *error = TEXT("LinearGradient.radial outside 0..=15; publish a valid value");
        return false;
    }
    if (self->above_count > 3) {
        *error = TEXT("LinearGradient.above_count outside 0..=3; publish a valid value");
        return false;
    }
#else
    (void)self;
    (void)error;
#endif
    return true;
}

// scene-images-typography.rs:6966-6966
const enum scene_table TEXT_SELECTION_TABLE = SCENE_TABLE_TEXT_SELECTION;

// scene-images-typography.rs:6978-6979
bool text_selection_validate(struct text_selection self, struct slice *error) {
    if (self.enabled > 1) {
        *error = TEXT("TextSelection.enabled outside 0..=1; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:6983-6983
const enum scene_table KEYBOARD_HINTS_TABLE = SCENE_TABLE_KEYBOARD_HINTS;

// scene-images-typography.rs:6995-6996
bool keyboard_hints_validate(struct keyboard_hints self, struct slice *error) {
    if (self.flags > 107) {
        *error = TEXT("KeyboardHints.flags outside 0..=107; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:7000-7000
const enum scene_table SCROLL_PLACEMENT_TABLE = SCENE_TABLE_SCROLL_PLACEMENT;

// scene-images-typography.rs:7012-7014
bool scroll_placement_validate(struct scroll_placement self, struct slice *error) {
    if (self.kind > 2) {
        *error = TEXT("ScrollPlacement.kind outside 0..=2; publish a valid value");
        return false;
    }
    if (!isfinite(self.total)) {
        *error = TEXT("ScrollPlacement.total must be finite; publish a valid value");
        return false;
    }
    return true;
}
#endif

// scene-images-typography.rs:7018-7018
const enum scene_table BORDER_PATTERN_TABLE = SCENE_TABLE_BORDER_PATTERN;

// scene-images-typography.rs:7030-7031
bool border_pattern_validate(struct border_pattern self, struct slice *error) {
    uint32_t pattern = self.styles & ((1u << BORDER_PATTERN_ACCENT_SHIFT) - 1);
    bool bad = self.styles == 0;
    for (uint32_t i = 0; i < 4 && !bad; i++) {
        uint8_t byte = (pattern >> (8 * i)) & 0xff;
        if (byte == 0)
            continue;
        struct kernel_border_style_option style = kernel_border_style_of(byte);
        bad = !style.some
              || (style.value != KERNEL_BORDER_STYLE_DASHED && style.value != KERNEL_BORDER_STYLE_DOTTED);
    }
    if (bad) {
        *error = TEXT("BorderPattern.styles requires a pattern or accent and only valid edge tags");
        return false;
    }
    return true;
}

#if EXACT_NATIVE
// scene-images-typography.rs:7035-7035
const enum scene_table SYSTEM_BARS_TABLE = SCENE_TABLE_SYSTEM_BARS;

// scene-images-typography.rs:7047-7050
bool system_bars_validate(struct system_bars self, struct slice *error) {
    if (self.style > 3) {
        *error = TEXT("SystemBars.style outside 0..=3; publish a valid value");
        return false;
    }
    if (self.visibility > 2) {
        *error = TEXT("SystemBars.visibility outside 0..=2; publish a valid value");
        return false;
    }
    if (self.fade > 1) {
        *error = TEXT("SystemBars.fade outside 0..=1; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:7054-7054
const enum scene_table SCENE_SCROLL_POLICY_TABLE = SCENE_TABLE_SCROLL_POLICY;

// scene-images-typography.rs:7066-7068
bool scene_scroll_policy_validate(const struct scene_scroll_policy *self, struct slice *error) {
    if (self->mode > 4) {
        *error = TEXT("ScrollPolicy.mode outside 0..=4; publish a valid value");
        return false;
    }
    if (self->indicators > 2) {
        *error = TEXT("ScrollPolicy.indicators outside 0..=2; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:7072-7072
const enum scene_table VIEW_MARGINS_TABLE = SCENE_TABLE_VIEW_MARGINS;

// scene-images-typography.rs:7084-7087
bool view_margins_validate(struct view_margins self, struct slice *error) {
    if (self.mode > 2) {
        *error = TEXT("ViewMargins.mode outside 0..=2; publish a valid value");
        return false;
    }
    if (self.preserve > 2) {
        *error = TEXT("ViewMargins.preserve outside 0..=2; publish a valid value");
        return false;
    }
    if (self.from_safe_area > 2) {
        *error = TEXT("ViewMargins.from_safe_area outside 0..=2; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:7091-7091
const enum scene_table SCENE_CONTROLLER_MARGINS_TABLE = SCENE_TABLE_CONTROLLER_MARGINS;

// scene-images-typography.rs:7103-7104
bool scene_controller_margins_validate(struct scene_controller_margins self, struct slice *error) {
    if (self.minimum > 2) {
        *error = TEXT("ControllerMargins.minimum outside 0..=2; publish a valid value");
        return false;
    }
    return true;
}

// scene-images-typography.rs:7108-7108
const enum scene_table SCENE_SCROLL_POSITION_TABLE = SCENE_TABLE_SCROLL_POSITION;

// scene-images-typography.rs:7120-7121
bool scene_scroll_position_validate(struct scene_scroll_position self, struct slice *error) {
    if (self.axes < 1 || self.axes > 6) {
        *error = TEXT("ScrollPosition.axes outside 1..=6; publish a valid value");
        return false;
    }
    return true;
}
#endif

#if EXACT_NATIVE || EXACT_MARKDOWN_LABELS
// scene-images-typography.rs:7125-7125
const enum scene_table SCENE_MARKDOWN_RUNS_TABLE = SCENE_TABLE_MARKDOWN_RUNS;
#endif

#if EXACT_AUDIO
// scene-images-typography.rs:7141-7141
const enum scene_table AUDIO_PLAYBACK_TABLE = SCENE_TABLE_AUDIO_PLAYBACK;

// scene-images-typography.rs:7153-7155
bool audio_playback_validate(struct audio_playback self, struct slice *error) {
    if (!(self.volume >= 0.0 && self.volume <= 1.0)) {
        *error = TEXT("AudioPlayback.volume outside 0.0..=1.0; publish a valid value");
        return false;
    }
    if (!(self.rate >= 0.25 && self.rate <= 4.0)) {
        *error = TEXT("AudioPlayback.rate outside 0.25..=4.0; publish a valid value");
        return false;
    }
    return true;
}
#endif

#if EXACT_HATCHES
// scene-images-typography.rs:7159-7159
const enum scene_table HATCH_TABLE = SCENE_TABLE_HATCH;
#endif

#if EXACT_NATIVE
// scene-images-typography.rs:7175-7175
const enum scene_table PARAGRAPH_LINKS_TABLE = SCENE_TABLE_PARAGRAPH_LINKS;

// scene-images-typography.rs:7191-7191
const enum scene_table BUTTON_FACE_TABLE = SCENE_TABLE_BUTTON_FACE;

// scene-images-typography.rs:7203-7210
bool button_face_validate(const struct button_face *self, struct slice *error) {
    if (self->style > 12) {
        *error = TEXT("ButtonFace.style outside 0..=12; publish a valid value");
        return false;
    }
    if (self->control_size > 4) {
        *error = TEXT("ButtonFace.control_size outside 0..=4; publish a valid value");
        return false;
    }
    if (self->image_placement > 4) {
        *error = TEXT("ButtonFace.image_placement outside 0..=4; publish a valid value");
        return false;
    }
    if (self->flags > 127) {
        *error = TEXT("ButtonFace.flags outside 0..=127; publish a valid value");
        return false;
    }
    if (self->corner_style > 6) {
        *error = TEXT("ButtonFace.corner_style outside 0..=6; publish a valid value");
        return false;
    }
    if (self->text_align > 5) {
        *error = TEXT("ButtonFace.text_align outside 0..=5; publish a valid value");
        return false;
    }
    if (self->line_break > 2) {
        *error = TEXT("ButtonFace.line_break outside 0..=2; publish a valid value");
        return false;
    }
    return true;
}
#endif

#if EXACT_FIELD_DECORATIONS
// scene-images-typography.rs:7214-7214
const enum scene_table FIELD_DECORATIONS_TABLE = SCENE_TABLE_FIELD_DECORATIONS;
#endif

#if EXACT_NATIVE
// scene-images-typography.rs:7230-7230
const enum scene_table ROUTE_SOURCE_TABLE = SCENE_TABLE_ROUTE_SOURCE;

// scene-images-typography.rs:7246-7246
const enum scene_table ACCESS_ACTIONS_TABLE = SCENE_TABLE_ACCESS_ACTIONS;

// scene-images-typography.rs:7262-7262
const enum scene_table ACCESS_DETAILS_TABLE = SCENE_TABLE_ACCESS_DETAILS;
#endif

#if EXACT_SCENE_COLOURS
// scene-images-typography.rs:7278-7278
const enum scene_table COLOUR_ROLES_TABLE = SCENE_TABLE_COLOUR_ROLES;

// scene-images-typography.rs:7290-7291
bool colour_roles_validate(const struct colour_roles *self, struct slice *error) {
    if (self->inset > 15) {
        *error = TEXT("ColourRoles.inset outside 0..=15; publish a valid value");
        return false;
    }
    return true;
}
#endif

#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
// scene-images-typography.rs:7295-7295
const enum scene_table ROW_TEMPLATE_TABLE = SCENE_TABLE_ROW_TEMPLATE;

// scene-images-typography.rs:7311-7311
const enum scene_table RUNTIME_VECTOR_TABLE = SCENE_TABLE_RUNTIME_VECTOR;

// scene-images-typography.rs:7327-7327
const enum scene_table VECTOR_HIT_TARGET_TABLE = SCENE_TABLE_VECTOR_HIT_TARGET;
#endif

#if (EXACT_TEXT_LANGUAGE || EXACT_SCENE_COLOURS) && (EXACT_TEXT_LANGUAGE || !EXACT_ANDROID)
// scene-images-typography.rs:7343-7343
const enum scene_table SCENE_TEXT_LANGUAGE_TABLE = SCENE_TABLE_TEXT_LANGUAGE;
#endif

#if (EXACT_SCROLL_CLIP || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_CLIP || !EXACT_ANDROID)
// scene-images-typography.rs:7359-7359
const enum scene_table SCROLL_CLIP_TABLE = SCENE_TABLE_SCROLL_CLIP;
#endif

#if (EXACT_HOVER_LOOK || EXACT_SCENE_COLOURS) && (EXACT_HOVER_LOOK || !EXACT_ANDROID)
// scene-images-typography.rs:7375-7375
const enum scene_table HOVER_FEEDBACK_TABLE = SCENE_TABLE_HOVER_FEEDBACK;

// scene-images-typography.rs:7387-7391
bool hover_feedback_validate(const struct hover_feedback *self, struct slice *error) {
    if (self->flags > 4095) {
        *error = TEXT("HoverFeedback.flags outside 0..=4095; publish a valid value");
        return false;
    }
    if (!(self->opacity >= 0.0 && self->opacity <= 1.0)) {
        *error = TEXT("HoverFeedback.opacity outside 0.0..=1.0; publish a valid value");
        return false;
    }
    if (!isfinite(self->scale_x) || self->scale_x < 0.0) {
        *error = TEXT("HoverFeedback.scale_x must be finite and non-negative; publish a valid value");
        return false;
    }
    if (!isfinite(self->scale_y) || self->scale_y < 0.0) {
        *error = TEXT("HoverFeedback.scale_y must be finite and non-negative; publish a valid value");
        return false;
    }
    return true;
}
#endif

#if (EXACT_SCROLL_ZOOM || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_ZOOM || !EXACT_ANDROID)
// scene-images-typography.rs:7395-7395
const enum scene_table SCROLL_ZOOM_TABLE = SCENE_TABLE_SCROLL_ZOOM;
#endif

// The tier a host gives a node's row.
static enum tier scene_sides_host_tier(enum host host, enum tier uikit, enum tier painted, enum tier appkit) {
    switch (host) {
    case HOST_UIKIT:
        return uikit;
    case HOST_PAINTED:
        return painted;
    case HOST_APPKIT:
        return appkit;
    }
    UNREACHABLE("scene host");
}

static enum tier scene_sides_raise(enum tier t, enum tier r) {
    return (uint32_t)r > (uint32_t)t ? r : t;
}

// scene-images-typography.rs:7412-7531
enum tier scene_sides_tier(const struct scene_sides *self, uint32_t node, enum host host, enum tier own) {
    enum tier t = own;
    if (u64_scene_paint_slice_pair_map_has(self->paints, node))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_VIEW, TIER_LAYER, TIER_VIEW));
    struct scene_paint_order_slice_pair *stacking =
        u64_scene_paint_order_slice_pair_map_get(self->stacking, node);
    if (stacking && (stacking->first.isolated != 0 || stacking->first.rank != 1))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_VIEW, TIER_NOTHING, TIER_VIEW));
    if (u64_clip_rect_slice_pair_map_has(self->clips, node))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_VIEW, TIER_NOTHING, TIER_VIEW));
    if (u64_scene_dialog_slice_pair_map_has(self->dialogs, node))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_VIEW, TIER_NOTHING, TIER_VIEW));
    if (u64_scene_effect_slice_pair_map_has(self->effects, node))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_VIEW, TIER_NOTHING, TIER_VIEW));
    if (u64_scene_href_slice_pair_map_has(self->hrefs, node))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_VIEW, TIER_NOTHING, TIER_VIEW));
    if (u64_gesture_slice_pair_map_has(self->gestures, node))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_VIEW, TIER_NOTHING, TIER_VIEW));
    if (u64_reorder_slice_pair_map_has(self->reorders, node))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_VIEW, TIER_NOTHING, TIER_VIEW));
    if (u64_scene_covered_slice_pair_map_has(self->covered, node))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_VIEW, TIER_NOTHING, TIER_VIEW));
    if (u64_scene_material_slice_pair_map_has(self->materials, node))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_VIEW, TIER_NOTHING, TIER_VIEW));
    if (u64_tab_bar_slice_pair_map_has(self->tab_bars, node))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_VIEW, TIER_NOTHING, TIER_VIEW));
    if (u64_tab_bar_accessory_slice_pair_map_has(self->tab_bar_accessories, node))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_VIEW, TIER_NOTHING, TIER_VIEW));
    if (u64_scene_box_shadow_slice_pair_map_has(self->shadows, node))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_LAYER, TIER_NOTHING, TIER_LAYER));
    if (u64_transform_slice_pair_map_has(self->transforms, node))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_VIEW, TIER_NOTHING, TIER_VIEW));
    if (u64_form_control_slice_pair_map_has(self->form_controls, node))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_VIEW, TIER_NOTHING, TIER_VIEW));
    if (u64_scene_drag_offer_slice_pair_map_has(self->drag_offers, node))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_VIEW, TIER_NOTHING, TIER_VIEW));
    if (u64_drop_target_slice_pair_map_has(self->drop_targets, node))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_VIEW, TIER_NOTHING, TIER_VIEW));
    if (u64_press_feedback_slice_pair_map_has(self->press_feedback, node))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_VIEW, TIER_NOTHING, TIER_VIEW));
    if (u64_keyframe_anim_slice_pair_map_has(self->keyframe_anims, node))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_VIEW, TIER_NOTHING, TIER_VIEW));
    if (u64_linear_gradient_slice_pair_map_has(self->gradients, node))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_VIEW, TIER_NOTHING, TIER_VIEW));
    struct text_selection_slice_pair *selection =
        u64_text_selection_slice_pair_map_get(self->text_selections, node);
    if (selection && selection->first.enabled != 0)
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_VIEW, TIER_NOTHING, TIER_VIEW));
    if (u64_system_bars_slice_pair_map_has(self->system_bars, node))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_VIEW, TIER_NOTHING, TIER_VIEW));
    if (u64_scene_scroll_policy_slice_pair_map_has(self->scroll_policies, node))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_VIEW, TIER_NOTHING, TIER_VIEW));
    if (u64_view_margins_slice_pair_map_has(self->view_margins, node))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_VIEW, TIER_NOTHING, TIER_VIEW));
    if (u64_scene_scroll_position_slice_pair_map_has(self->scroll_positions, node))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_VIEW, TIER_NOTHING, TIER_VIEW));
#if EXACT_HATCHES
    if (u64_hatch_slice_pair_map_has(self->hatches, node))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_VIEW, TIER_NOTHING, TIER_VIEW));
#endif
    if (u64_button_face_slice_pair_map_has(self->button_faces, node))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_NOTHING, TIER_NOTHING, TIER_NOTHING));
    if (u64_access_actions_slice_pair_map_has(self->access_actions, node))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_NOTHING, TIER_NOTHING, TIER_NOTHING));
    if (u64_access_details_slice_pair_map_has(self->access_details, node))
        t = scene_sides_raise(t, scene_sides_host_tier(host, TIER_NOTHING, TIER_NOTHING, TIER_NOTHING));
    return t;
}

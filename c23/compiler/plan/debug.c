// The `{:?}` text of types of plan.h: what messages and tests show.
#include "plan.h"

void event_kind_debug(struct builder *b, enum event_kind x) {
    switch (x) {
    case EVENT_KIND_PRESS:
        put(b, TEXT("Press"));
        break;
    case EVENT_KIND_CHANGE:
        put(b, TEXT("Change"));
        break;
    case EVENT_KIND_HOVER:
        put(b, TEXT("Hover"));
        break;
    case EVENT_KIND_FOCUS:
        put(b, TEXT("Focus"));
        break;
    case EVENT_KIND_BLUR:
        put(b, TEXT("Blur"));
        break;
    case EVENT_KIND_KEY:
        put(b, TEXT("Key"));
        break;
    case EVENT_KIND_SUBMIT:
        put(b, TEXT("Submit"));
        break;
    case EVENT_KIND_LOAD:
        put(b, TEXT("Load"));
        break;
    case EVENT_KIND_MESSAGE:
        put(b, TEXT("Message"));
        break;
    case EVENT_KIND_CONTEXTMENU:
        put(b, TEXT("Contextmenu"));
        break;
    case EVENT_KIND_DBLCLICK:
        put(b, TEXT("Dblclick"));
        break;
    case EVENT_KIND_SWIPERIGHT:
        put(b, TEXT("Swiperight"));
        break;
    case EVENT_KIND_SCROLL:
        put(b, TEXT("Scroll"));
        break;
    case EVENT_KIND_NAVIGATE:
        put(b, TEXT("Navigate"));
        break;
    case EVENT_KIND_HEIGHTRELEASE:
        put(b, TEXT("Heightrelease"));
        break;
    case EVENT_KIND_TRANSFORMGEOMETRY:
        put(b, TEXT("Transformgeometry"));
        break;
    case EVENT_KIND_TRANSFORMRELEASE:
        put(b, TEXT("Transformrelease"));
        break;
    case EVENT_KIND_REORDERDROP:
        put(b, TEXT("Reorderdrop"));
        break;
    case EVENT_KIND_REACHSTART:
        put(b, TEXT("Reachstart"));
        break;
    case EVENT_KIND_REACHEND:
        put(b, TEXT("Reachend"));
        break;
    case EVENT_KIND_LOADEDMETADATA:
        put(b, TEXT("Loadedmetadata"));
        break;
    case EVENT_KIND_DURATIONCHANGE:
        put(b, TEXT("Durationchange"));
        break;
    case EVENT_KIND_TIMEUPDATE:
        put(b, TEXT("Timeupdate"));
        break;
    case EVENT_KIND_PLAY:
        put(b, TEXT("Play"));
        break;
    case EVENT_KIND_PLAYING:
        put(b, TEXT("Playing"));
        break;
    case EVENT_KIND_PAUSE:
        put(b, TEXT("Pause"));
        break;
    case EVENT_KIND_ENDED:
        put(b, TEXT("Ended"));
        break;
    case EVENT_KIND_WAITING:
        put(b, TEXT("Waiting"));
        break;
    case EVENT_KIND_SEEKING:
        put(b, TEXT("Seeking"));
        break;
    case EVENT_KIND_SEEKED:
        put(b, TEXT("Seeked"));
        break;
    case EVENT_KIND_RATECHANGE:
        put(b, TEXT("Ratechange"));
        break;
    case EVENT_KIND_VOLUMECHANGE:
        put(b, TEXT("Volumechange"));
        break;
    case EVENT_KIND_ERROR:
        put(b, TEXT("Error"));
        break;
    case EVENT_KIND_CANPLAY:
        put(b, TEXT("Canplay"));
        break;
    case EVENT_KIND_PAN:
        put(b, TEXT("Pan"));
        break;
    case EVENT_KIND_SELECT:
        put(b, TEXT("Select"));
        break;
    case EVENT_KIND_REFRESH:
        put(b, TEXT("Refresh"));
        break;
    case EVENT_KIND_INPUT:
        put(b, TEXT("Input"));
        break;
    case EVENT_KIND_CANCEL:
        put(b, TEXT("Cancel"));
        break;
    case EVENT_KIND_PANRELEASE:
        put(b, TEXT("Panrelease"));
        break;
    case EVENT_KIND_POINTERDOWN:
        put(b, TEXT("Pointerdown"));
        break;
    case EVENT_KIND_POINTERUP:
        put(b, TEXT("Pointerup"));
        break;
    case EVENT_KIND_POINTERMOVE:
        put(b, TEXT("Pointermove"));
        break;
    case EVENT_KIND_COPY:
        put(b, TEXT("Copy"));
        break;
    case EVENT_KIND_CUT:
        put(b, TEXT("Cut"));
        break;
    case EVENT_KIND_PASTE:
        put(b, TEXT("Paste"));
        break;
    case EVENT_KIND_SELECTIONCHANGE:
        put(b, TEXT("Selectionchange"));
        break;
    case EVENT_KIND_BEFOREUNLOAD:
        put(b, TEXT("Beforeunload"));
        break;
    case EVENT_KIND_WHEEL:
        put(b, TEXT("Wheel"));
        break;
    case EVENT_KIND_DROP:
        put(b, TEXT("Drop"));
        break;
    case EVENT_KIND_RESIZE:
        put(b, TEXT("Resize"));
        break;
    case EVENT_KIND_SEEKBACKWARD:
        put(b, TEXT("Seekbackward"));
        break;
    case EVENT_KIND_SEEKFORWARD:
        put(b, TEXT("Seekforward"));
        break;
    case EVENT_KIND_SEEKTO:
        put(b, TEXT("Seekto"));
        break;
    case EVENT_KIND_PREVIOUSTRACK:
        put(b, TEXT("Previoustrack"));
        break;
    case EVENT_KIND_NEXTTRACK:
        put(b, TEXT("Nexttrack"));
        break;
    case EVENT_KIND_STOP:
        put(b, TEXT("Stop"));
        break;
    case EVENT_KIND_FULLSCREENCHANGE:
        put(b, TEXT("Fullscreenchange"));
        break;
    case EVENT_KIND_KEYUP:
        put(b, TEXT("Keyup"));
        break;
    case EVENT_KIND_KEYCAPTURE:
        put(b, TEXT("Keycapture"));
        break;
    case EVENT_KIND_INTERSECT:
        put(b, TEXT("Intersect"));
        break;
    case EVENT_KIND_FOCUSIN:
        put(b, TEXT("Focusin"));
        break;
    case EVENT_KIND_FOCUSOUT:
        put(b, TEXT("Focusout"));
        break;
    case EVENT_KIND_CLOSE:
        put(b, TEXT("Close"));
        break;
    case EVENT_KIND_TOGGLE:
        put(b, TEXT("Toggle"));
        break;
    case EVENT_KIND_SCROLLEND:
        put(b, TEXT("Scrollend"));
        break;
    case EVENT_KIND_BEFOREINPUT:
        put(b, TEXT("Beforeinput"));
        break;
    case EVENT_KIND_MIDIMESSAGE:
        put(b, TEXT("Midimessage"));
        break;
    case EVENT_KIND_DRAGENTER:
        put(b, TEXT("Dragenter"));
        break;
    case EVENT_KIND_DRAGLEAVE:
        put(b, TEXT("Dragleave"));
        break;
    case EVENT_KIND_CURRENTENTRYCHANGE:
        put(b, TEXT("Currententrychange"));
        break;
    case EVENT_KIND_NAVIGATESUCCESS:
        put(b, TEXT("Navigatesuccess"));
        break;
    case EVENT_KIND_NAVIGATEERROR:
        put(b, TEXT("Navigateerror"));
        break;
    case EVENT_KIND_ATOMPRESS:
        put(b, TEXT("Atompress"));
        break;
    case EVENT_KIND_NEWWINDOW:
        put(b, TEXT("Newwindow"));
        break;
    case EVENT_KIND_DOWNLOAD:
        put(b, TEXT("Download"));
        break;
    case EVENT_KIND_CAPTURE:
        put(b, TEXT("Capture"));
        break;
    case EVENT_KIND_USERPROMPTOPENED:
        put(b, TEXT("Userpromptopened"));
        break;
    case EVENT_KIND_ENTERPICTUREINPICTURE:
        put(b, TEXT("Enterpictureinpicture"));
        break;
    case EVENT_KIND_LEAVEPICTUREINPICTURE:
        put(b, TEXT("Leavepictureinpicture"));
        break;
    case EVENT_KIND_PICTUREINPICTUREERROR:
        put(b, TEXT("Pictureinpictureerror"));
        break;
    case EVENT_KIND_HISTORYSWIPE:
        put(b, TEXT("Historyswipe"));
        break;
    case EVENT_KIND_SWIPELEFT:
        put(b, TEXT("Swipeleft"));
        break;
    case EVENT_KIND_SCROLLDRAGSTART:
        put(b, TEXT("Scrolldragstart"));
        break;
    case EVENT_KIND_SCROLLDRAGEND:
        put(b, TEXT("Scrolldragend"));
        break;
    case EVENT_KIND_DETENTRELEASE:
        put(b, TEXT("Detentrelease"));
        break;
    case EVENT_KIND_LONGPRESS:
        put(b, TEXT("Longpress"));
        break;
    case EVENT_KIND_KEYBOARDGEOMETRYCHANGE:
        put(b, TEXT("Keyboardgeometrychange"));
        break;
    case EVENT_KIND_DRAGSTART:
        put(b, TEXT("Dragstart"));
        break;
    case EVENT_KIND_DRAGEND:
        put(b, TEXT("Dragend"));
        break;
    case EVENT_KIND_DRAGOVER:
        put(b, TEXT("Dragover"));
        break;
    case EVENT_KIND_PANCANCEL:
        put(b, TEXT("Pancancel"));
        break;
    case EVENT_KIND_COMPOSITIONEND:
        put(b, TEXT("Compositionend"));
        break;
    case EVENT_KIND_COMPOSITIONSTART:
        put(b, TEXT("Compositionstart"));
        break;
    case EVENT_KIND_POINTERCANCEL:
        put(b, TEXT("Pointercancel"));
        break;
    case EVENT_KIND_SCROLLSNAPCHANGE:
        put(b, TEXT("Scrollsnapchange"));
        break;
    case EVENT_KIND_DELETE:
        put(b, TEXT("Delete"));
        break;
    case EVENT_KIND_ACCESSIBILITYFOCUSCHANGE:
        put(b, TEXT("Accessibilityfocuschange"));
        break;
    }
}

void region_kind_debug(struct builder *b, enum region_kind x) {
    switch (x) {
    case REGION_KIND_WHEN:
        put(b, TEXT("When"));
        break;
    case REGION_KIND_MATCH:
        put(b, TEXT("Match"));
        break;
    case REGION_KIND_EACH:
        put(b, TEXT("Each"));
        break;
    }
}

void code_error_debug(struct builder *b, const struct code_error *x) {
    switch (x->kind) {
    case CODE_ERROR_EMPTY:
        put(b, TEXT("Empty"));
        break;
    case CODE_ERROR_TRUNCATED:
        put(b, TEXT("Truncated { "));
        put(b, TEXT("pc: "));
        put_format(b, "{}", x->truncated.pc);
        put(b, TEXT(" }"));
        break;
    case CODE_ERROR_UNKNOWN_OPCODE:
        put(b, TEXT("UnknownOpcode { "));
        put(b, TEXT("pc: "));
        put_format(b, "{}", x->unknown_opcode.pc);
        put(b, TEXT(", byte: "));
        put_format(b, "{}", x->unknown_opcode.byte);
        put(b, TEXT(" }"));
        break;
    case CODE_ERROR_NON_FINITE:
        put(b, TEXT("NonFinite { "));
        put(b, TEXT("pc: "));
        put_format(b, "{}", x->non_finite.pc);
        put(b, TEXT(" }"));
        break;
    case CODE_ERROR_BAD_INDEX:
        put(b, TEXT("BadIndex { "));
        put(b, TEXT("pc: "));
        put_format(b, "{}", x->bad_index.pc);
        put(b, TEXT(", table: "));
        put_text_debug(b, x->bad_index.table);
        put(b, TEXT(", index: "));
        put_format(b, "{}", x->bad_index.index);
        put(b, TEXT(" }"));
        break;
    case CODE_ERROR_BAD_ENUM:
        put(b, TEXT("BadEnum { "));
        put(b, TEXT("pc: "));
        put_format(b, "{}", x->bad_enum.pc);
        put(b, TEXT(", name: "));
        put_text_debug(b, x->bad_enum.name);
        put(b, TEXT(", value: "));
        put_format(b, "{}", x->bad_enum.value);
        put(b, TEXT(" }"));
        break;
    case CODE_ERROR_NO_RETURN:
        put(b, TEXT("NoReturn"));
        break;
    case CODE_ERROR_BAD_JUMP:
        put(b, TEXT("BadJump { "));
        put(b, TEXT("pc: "));
        put_format(b, "{}", x->bad_jump.pc);
        put(b, TEXT(", target: "));
        put_format(b, "{}", x->bad_jump.target);
        put(b, TEXT(" }"));
        break;
    }
}

void plan_error_debug(struct builder *b, const struct plan_error *x) {
    switch (x->kind) {
    case PLAN_ERROR_TRUNCATED:
        put(b, TEXT("Truncated { "));
        put(b, TEXT("needed: "));
        put_format(b, "{}", x->truncated.needed);
        put(b, TEXT(", available: "));
        put_format(b, "{}", x->truncated.available);
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_BAD_MAGIC:
        put(b, TEXT("BadMagic"));
        break;
    case PLAN_ERROR_DERIVE_ORDER:
        put(b, TEXT("DeriveOrder { "));
        put(b, TEXT("row: "));
        put_format(b, "{}", x->derive_order.row);
        put(b, TEXT(", dependency: "));
        put_format(b, "{}", x->derive_order.dependency);
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_WRONG_ENTRY:
        put(b, TEXT("WrongEntry"));
        break;
    case PLAN_ERROR_WRONG_SURFACE:
        put(b, TEXT("WrongSurface { "));
        put(b, TEXT("plan: "));
        put_text_debug(b, x->wrong_surface.plan);
        put(b, TEXT(", host: "));
        put_text_debug(b, x->wrong_surface.host);
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_UNSUPPORTED_VERSION:
        put(b, TEXT("UnsupportedVersion("));
        put_format(b, "{}", x->unsupported_version);
        put(b, TEXT(")"));
        break;
    case PLAN_ERROR_FORMAT_DIGEST_MISMATCH:
        put(b, TEXT("FormatDigestMismatch { "));
        put(b, TEXT("expected: "));
        put_format(b, "{}", x->format_digest_mismatch.expected);
        put(b, TEXT(", actual: "));
        put_format(b, "{}", x->format_digest_mismatch.actual);
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_UNADMITTED_TABLE:
        put(b, TEXT("UnadmittedTable { "));
        put(b, TEXT("id: "));
        put_format(b, "{}", x->unadmitted_table.id);
        put(b, TEXT(", table: "));
        put_text_debug(b, x->unadmitted_table.table);
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_TABLE_DIGEST_MISMATCH:
        put(b, TEXT("TableDigestMismatch { "));
        put(b, TEXT("table: "));
        put_text_debug(b, x->table_digest_mismatch.table);
        put(b, TEXT(", expected: "));
        put_format(b, "{}", x->table_digest_mismatch.expected);
        put(b, TEXT(", actual: "));
        put_format(b, "{}", x->table_digest_mismatch.actual);
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_BAD_COUNT:
        put(b, TEXT("BadCount("));
        put_format(b, "{}", x->bad_count);
        put(b, TEXT(")"));
        break;
    case PLAN_ERROR_BAD_UTF8:
        put(b, TEXT("BadUtf8"));
        break;
    case PLAN_ERROR_TRAILING_BYTES:
        put(b, TEXT("TrailingBytes("));
        put_format(b, "{}", x->trailing_bytes);
        put(b, TEXT(")"));
        break;
    case PLAN_ERROR_UNKNOWN_ENUM:
        put(b, TEXT("UnknownEnum { "));
        put(b, TEXT("table: "));
        put_text_debug(b, x->unknown_enum.table);
        put(b, TEXT(", field: "));
        put_text_debug(b, x->unknown_enum.field);
        put(b, TEXT(", value: "));
        put_format(b, "{}", x->unknown_enum.value);
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_BAD_REFERENCE:
        put(b, TEXT("BadReference { "));
        put(b, TEXT("table: "));
        put_text_debug(b, x->bad_reference.table);
        put(b, TEXT(", row: "));
        put_format(b, "{}", x->bad_reference.row);
        put(b, TEXT(", field: "));
        put_text_debug(b, x->bad_reference.field);
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_BAD_CODE:
        put(b, TEXT("BadCode { "));
        put(b, TEXT("table: "));
        put_text_debug(b, x->bad_code.table);
        put(b, TEXT(", row: "));
        put_format(b, "{}", x->bad_code.row);
        put(b, TEXT(", field: "));
        put_text_debug(b, x->bad_code.field);
        put(b, TEXT(", error: "));
        code_error_debug(b, &x->bad_code.error);
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_UNKNOWN_VALUE_TAG:
        put(b, TEXT("UnknownValueTag("));
        put_format(b, "{}", x->unknown_value_tag);
        put(b, TEXT(")"));
        break;
    case PLAN_ERROR_NON_FINITE_VALUE:
        put(b, TEXT("NonFiniteValue"));
        break;
    case PLAN_ERROR_VALUE_TOO_DEEP:
        put(b, TEXT("ValueTooDeep"));
        break;
    case PLAN_ERROR_REGION_ARMS:
        put(b, TEXT("RegionArms { "));
        put(b, TEXT("region: "));
        put_format(b, "{}", x->region_arms.region);
        put(b, TEXT(", kind: "));
        region_kind_debug(b, x->region_arms.kind);
        put(b, TEXT(", arms: "));
        put_format(b, "{}", x->region_arms.arms);
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_ARM_OWNER:
        put(b, TEXT("ArmOwner { "));
        put(b, TEXT("arm: "));
        put_format(b, "{}", x->arm_owner.arm);
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_TIMER_WAIT:
        put(b, TEXT("TimerWait { "));
        put(b, TEXT("timer: "));
        put_format(b, "{}", x->timer_wait.timer);
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_ZERO_INTERVAL:
        put(b, TEXT("ZeroInterval { "));
        put(b, TEXT("timer: "));
        put_format(b, "{}", x->zero_interval.timer);
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_FRAME_TIMER:
        put(b, TEXT("FrameTimer { "));
        put(b, TEXT("timer: "));
        put_format(b, "{}", x->frame_timer.timer);
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_TIMER_DELAY:
        put(b, TEXT("TimerDelay { "));
        put(b, TEXT("timer: "));
        put_format(b, "{}", x->timer_delay.timer);
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_MUTATION_SLOT_OWNED:
        put(b, TEXT("MutationSlotOwned { "));
        put(b, TEXT("mutation: "));
        put_format(b, "{}", x->mutation_slot_owned.mutation);
        put(b, TEXT(", slot: "));
        put_format(b, "{}", x->mutation_slot_owned.slot);
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_MUTATION_SLOT_TYPE:
        put(b, TEXT("MutationSlotType { "));
        put(b, TEXT("mutation: "));
        put_format(b, "{}", x->mutation_slot_type.mutation);
        put(b, TEXT(", slot: "));
        put_format(b, "{}", x->mutation_slot_type.slot);
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_FACE_WEIGHT:
        put(b, TEXT("FaceWeight { "));
        put(b, TEXT("face: "));
        put_format(b, "{}", x->face_weight.face);
        put(b, TEXT(", weight: "));
        put_format(b, "{}", x->face_weight.weight);
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_FACE_STRETCH:
        put(b, TEXT("FaceStretch { "));
        put(b, TEXT("face: "));
        put_format(b, "{}", x->face_stretch.face);
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_FACE_SOURCE:
        put(b, TEXT("FaceSource { "));
        put(b, TEXT("face: "));
        put_format(b, "{}", x->face_source.face);
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_DUPLICATE_FACE:
        put(b, TEXT("DuplicateFace { "));
        put(b, TEXT("family: "));
        put_format(b, "{}", x->duplicate_face.family);
        put(b, TEXT(", face: "));
        put_format(b, "{}", x->duplicate_face.face);
        put(b, TEXT(", weight: "));
        put_format(b, "{}", x->duplicate_face.weight);
        put(b, TEXT(", italic: "));
        put(b, x->duplicate_face.italic ? TEXT("true") : TEXT("false"));
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_STACK_MEMBERS:
        put(b, TEXT("StackMembers { "));
        put(b, TEXT("stack: "));
        put_format(b, "{}", x->stack_members.stack);
        put(b, TEXT(", members: "));
        put_format(b, "{}", x->stack_members.members);
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_STACK_MEMBER:
        put(b, TEXT("StackMember { "));
        put(b, TEXT("member: "));
        put_format(b, "{}", x->stack_member.member);
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_GENERIC_STACKS:
        put(b, TEXT("GenericStacks"));
        break;
    case PLAN_ERROR_TOO_MANY_STACKS:
        put(b, TEXT("TooManyStacks("));
        put_format(b, "{}", x->too_many_stacks);
        put(b, TEXT(")"));
        break;
    case PLAN_ERROR_SITE_TOO_DEEP:
        put(b, TEXT("SiteTooDeep { "));
        put(b, TEXT("table: "));
        put_text_debug(b, x->site_too_deep.table);
        put(b, TEXT(", row: "));
        put_format(b, "{}", x->site_too_deep.row);
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_TYPE_CYCLE:
        put(b, TEXT("TypeCycle { "));
        put(b, TEXT("ty: "));
        put_format(b, "{}", x->type_cycle.ty);
        put(b, TEXT(" }"));
        break;
    }
}

void collection_refusal_debug(struct builder *b, const struct collection_refusal *x) {
    switch (x->kind) {
    case COLLECTION_REFUSAL_COUNT:
        put(b, TEXT("Count"));
        break;
    case COLLECTION_REFUSAL_NAME:
        put(b, TEXT("Name"));
        break;
    case COLLECTION_REFUSAL_AUTHORITY:
        put(b, TEXT("Authority"));
        break;
    case COLLECTION_REFUSAL_ORDER:
        put(b, TEXT("Order"));
        break;
    case COLLECTION_REFUSAL_PITCH:
        put(b, TEXT("Pitch"));
        break;
    case COLLECTION_REFUSAL_SHAPE:
        put(b, TEXT("Shape"));
        break;
    case COLLECTION_REFUSAL_KEY:
        put(b, TEXT("Key"));
        break;
    case COLLECTION_REFUSAL_REGION:
        put(b, TEXT("Region"));
        break;
    case COLLECTION_REFUSAL_ACTION:
        put(b, TEXT("Action"));
        break;
    case COLLECTION_REFUSAL_STATEMENT:
        put(b, TEXT("Statement"));
        break;
    case COLLECTION_REFUSAL_ARGUMENT:
        put(b, TEXT("Argument"));
        break;
    case COLLECTION_REFUSAL_RESULT_SLOT:
        put(b, TEXT("ResultSlot"));
        break;
    case COLLECTION_REFUSAL_STATUS_SLOT:
        put(b, TEXT("StatusSlot"));
        break;
    case COLLECTION_REFUSAL_BODY_GUARD:
        put(b, TEXT("BodyGuard"));
        break;
    case COLLECTION_REFUSAL_TOO_LARGE:
        put(b, TEXT("TooLarge"));
        break;
    case COLLECTION_REFUSAL_NO_PORT:
        put(b, TEXT("NoPort"));
        break;
    case COLLECTION_REFUSAL_REPLACE_WHOLE:
        put(b, TEXT("ReplaceWhole"));
        break;
    case COLLECTION_REFUSAL_SET_FIELDS:
        put(b, TEXT("SetFields"));
        break;
    case COLLECTION_REFUSAL_ACCOUNT_POLICY:
        put(b, TEXT("AccountPolicy"));
        break;
    case COLLECTION_REFUSAL_ACCOUNT_SOURCE:
        put(b, TEXT("AccountSource"));
        break;
    case COLLECTION_REFUSAL_ACCOUNT_PROJECTION:
        put(b, TEXT("AccountProjection"));
        break;
    case COLLECTION_REFUSAL_ACCOUNT_FETCH:
        put(b, TEXT("AccountFetch("));
        put_text_debug(b, x->account_fetch);
        put(b, TEXT(")"));
        break;
    case COLLECTION_REFUSAL_DECLARATION:
        put(b, TEXT("Declaration("));
        plan_error_debug(b, &x->declaration);
        put(b, TEXT(")"));
        break;
    case COLLECTION_REFUSAL_SOURCE:
        put(b, TEXT("Source"));
        break;
    }
}

void collection_error_debug(struct builder *b, const struct collection_error *x) {
    switch (x->kind) {
    case COLLECTION_ERROR_FORMAT:
        put(b, TEXT("Format("));
        plan_error_debug(b, &x->format);
        put(b, TEXT(")"));
        break;
    case COLLECTION_ERROR_COLLECTION:
        put(b, TEXT("Collection { "));
        put(b, TEXT("name: "));
        put_text_debug(b, x->collection.name);
        put(b, TEXT(", reason: "));
        collection_refusal_debug(b, &x->collection.reason);
        put(b, TEXT(" }"));
        break;
    case COLLECTION_ERROR_PRODUCT_LINKS:
        put(b, TEXT("ProductLinks { "));
        put(b, TEXT("name: "));
        put_text_debug(b, x->product_links.name);
        put(b, TEXT(" }"));
        break;
    }
}

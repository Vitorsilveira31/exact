// The plan format.
#ifndef COMPILER_PLAN_H
#define COMPILER_PLAN_H
#include "../syntax/syntax.h"
#include "../route/route.h"
#include "../stdlib/stdlib.h"

// One origin write at an action site.
enum collection_operation : uint8_t {
    COLLECTION_OPERATION_ADD = 0,
    COLLECTION_OPERATION_PUT = 1,
    COLLECTION_OPERATION_REMOVE = 2,
    COLLECTION_OPERATION_SET = 3,
};

// `ActivatePolicy` vocabulary; the wire ordinal is the index.
enum activate_policy : uint8_t {
    // `inferred`
    ACTIVATE_POLICY_INFERRED = 0,
    // `idle`
    ACTIVATE_POLICY_IDLE = 1,
    // `never`
    ACTIVATE_POLICY_NEVER = 2,
    // `interaction`
    ACTIVATE_POLICY_INTERACTION = 3,
};

// `BindingKind` vocabulary; the wire ordinal is the index.
enum binding_kind : uint8_t {
    // `prop`
    BINDING_KIND_PROP = 0,
    // `style`
    BINDING_KIND_STYLE = 1,
};

// `EventKind` vocabulary; the wire ordinal is the index.
enum event_kind : uint8_t {
    // `press`
    EVENT_KIND_PRESS = 0,
    // `change`
    EVENT_KIND_CHANGE = 1,
    // `hover`
    EVENT_KIND_HOVER = 2,
    // `focus`
    EVENT_KIND_FOCUS = 3,
    // `blur`
    EVENT_KIND_BLUR = 4,
    // `key`
    EVENT_KIND_KEY = 5,
    // `submit`
    EVENT_KIND_SUBMIT = 6,
    // `load`
    EVENT_KIND_LOAD = 7,
    // `message`
    EVENT_KIND_MESSAGE = 8,
    // `contextmenu`
    EVENT_KIND_CONTEXTMENU = 9,
    // `dblclick`
    EVENT_KIND_DBLCLICK = 10,
    // `swiperight`
    EVENT_KIND_SWIPERIGHT = 11,
    // `scroll`
    EVENT_KIND_SCROLL = 12,
    // `navigate`
    EVENT_KIND_NAVIGATE = 13,
    // `heightrelease`
    EVENT_KIND_HEIGHTRELEASE = 14,
    // `transformgeometry`
    EVENT_KIND_TRANSFORMGEOMETRY = 15,
    // `transformrelease`
    EVENT_KIND_TRANSFORMRELEASE = 16,
    // `reorderdrop`
    EVENT_KIND_REORDERDROP = 17,
    // `reachstart`
    EVENT_KIND_REACHSTART = 18,
    // `reachend`
    EVENT_KIND_REACHEND = 19,
    // `loadedmetadata`
    EVENT_KIND_LOADEDMETADATA = 20,
    // `durationchange`
    EVENT_KIND_DURATIONCHANGE = 21,
    // `timeupdate`
    EVENT_KIND_TIMEUPDATE = 22,
    // `play`
    EVENT_KIND_PLAY = 23,
    // `playing`
    EVENT_KIND_PLAYING = 24,
    // `pause`
    EVENT_KIND_PAUSE = 25,
    // `ended`
    EVENT_KIND_ENDED = 26,
    // `waiting`
    EVENT_KIND_WAITING = 27,
    // `seeking`
    EVENT_KIND_SEEKING = 28,
    // `seeked`
    EVENT_KIND_SEEKED = 29,
    // `ratechange`
    EVENT_KIND_RATECHANGE = 30,
    // `volumechange`
    EVENT_KIND_VOLUMECHANGE = 31,
    // `error`
    EVENT_KIND_ERROR = 32,
    // `canplay`
    EVENT_KIND_CANPLAY = 33,
    // `pan`
    EVENT_KIND_PAN = 34,
    // `select`
    EVENT_KIND_SELECT = 35,
    // `refresh`
    EVENT_KIND_REFRESH = 36,
    // `input`
    EVENT_KIND_INPUT = 37,
    // `cancel`
    EVENT_KIND_CANCEL = 38,
    // `panrelease`
    EVENT_KIND_PANRELEASE = 39,
    // `pointerdown`
    EVENT_KIND_POINTERDOWN = 40,
    // `pointerup`
    EVENT_KIND_POINTERUP = 41,
    // `pointermove`
    EVENT_KIND_POINTERMOVE = 42,
    // `copy`
    EVENT_KIND_COPY = 43,
    // `cut`
    EVENT_KIND_CUT = 44,
    // `paste`
    EVENT_KIND_PASTE = 45,
    // `selectionchange`
    EVENT_KIND_SELECTIONCHANGE = 46,
    // `beforeunload`
    EVENT_KIND_BEFOREUNLOAD = 47,
    // `wheel`
    EVENT_KIND_WHEEL = 48,
    // `drop`
    EVENT_KIND_DROP = 49,
    // `resize`
    EVENT_KIND_RESIZE = 50,
    // `seekbackward`
    EVENT_KIND_SEEKBACKWARD = 51,
    // `seekforward`
    EVENT_KIND_SEEKFORWARD = 52,
    // `seekto`
    EVENT_KIND_SEEKTO = 53,
    // `previoustrack`
    EVENT_KIND_PREVIOUSTRACK = 54,
    // `nexttrack`
    EVENT_KIND_NEXTTRACK = 55,
    // `stop`
    EVENT_KIND_STOP = 56,
    // `fullscreenchange`
    EVENT_KIND_FULLSCREENCHANGE = 57,
    // `keyup`
    EVENT_KIND_KEYUP = 58,
    // `keycapture`
    EVENT_KIND_KEYCAPTURE = 59,
    // `intersect`
    EVENT_KIND_INTERSECT = 60,
    // `focusin`
    EVENT_KIND_FOCUSIN = 61,
    // `focusout`
    EVENT_KIND_FOCUSOUT = 62,
    // `close`
    EVENT_KIND_CLOSE = 63,
    // `toggle`
    EVENT_KIND_TOGGLE = 64,
    // `scrollend`
    EVENT_KIND_SCROLLEND = 65,
    // `beforeinput`
    EVENT_KIND_BEFOREINPUT = 66,
    // `midimessage`
    EVENT_KIND_MIDIMESSAGE = 67,
    // `dragenter`
    EVENT_KIND_DRAGENTER = 68,
    // `dragleave`
    EVENT_KIND_DRAGLEAVE = 69,
    // `currententrychange`
    EVENT_KIND_CURRENTENTRYCHANGE = 70,
    // `navigatesuccess`
    EVENT_KIND_NAVIGATESUCCESS = 71,
    // `navigateerror`
    EVENT_KIND_NAVIGATEERROR = 72,
    // `atompress`
    EVENT_KIND_ATOMPRESS = 73,
    // `newwindow`
    EVENT_KIND_NEWWINDOW = 74,
    // `download`
    EVENT_KIND_DOWNLOAD = 75,
    // `capture`
    EVENT_KIND_CAPTURE = 76,
    // `userpromptopened`
    EVENT_KIND_USERPROMPTOPENED = 77,
    // `enterpictureinpicture`
    EVENT_KIND_ENTERPICTUREINPICTURE = 78,
    // `leavepictureinpicture`
    EVENT_KIND_LEAVEPICTUREINPICTURE = 79,
    // `pictureinpictureerror`
    EVENT_KIND_PICTUREINPICTUREERROR = 80,
    // `historyswipe`
    EVENT_KIND_HISTORYSWIPE = 81,
    // `swipeleft`
    EVENT_KIND_SWIPELEFT = 82,
    // `scrolldragstart`
    EVENT_KIND_SCROLLDRAGSTART = 83,
    // `scrolldragend`
    EVENT_KIND_SCROLLDRAGEND = 84,
    // `detentrelease`
    EVENT_KIND_DETENTRELEASE = 85,
    // `longpress`
    EVENT_KIND_LONGPRESS = 86,
    // `keyboardgeometrychange`
    EVENT_KIND_KEYBOARDGEOMETRYCHANGE = 87,
    // `dragstart`
    EVENT_KIND_DRAGSTART = 88,
    // `dragend`
    EVENT_KIND_DRAGEND = 89,
    // `dragover`
    EVENT_KIND_DRAGOVER = 90,
    // `pancancel`
    EVENT_KIND_PANCANCEL = 91,
    // `compositionend`
    EVENT_KIND_COMPOSITIONEND = 92,
    // `compositionstart`
    EVENT_KIND_COMPOSITIONSTART = 93,
    // `pointercancel`
    EVENT_KIND_POINTERCANCEL = 94,
    // `scrollsnapchange`
    EVENT_KIND_SCROLLSNAPCHANGE = 95,
    // `delete`
    EVENT_KIND_DELETE = 96,
    // `accessibilityfocuschange`
    EVENT_KIND_ACCESSIBILITYFOCUSCHANGE = 97,
};

// `MutationMode` vocabulary; the wire ordinal is the index.
enum generated_mutation_mode : uint8_t {
    // `newest`
    GENERATED_MUTATION_MODE_NEWEST = 0,
    // `queue`
    GENERATED_MUTATION_MODE_QUEUE = 1,
    // `parallel`
    GENERATED_MUTATION_MODE_PARALLEL = 2,
};

// `PaintPolicy` vocabulary; the wire ordinal is the index.
enum paint_policy : uint8_t {
    // `settled`
    PAINT_POLICY_SETTLED = 0,
    // `boot`
    PAINT_POLICY_BOOT = 1,
};

// `RegionKind` vocabulary; the wire ordinal is the index.
enum region_kind : uint8_t {
    // `when`
    REGION_KIND_WHEN = 0,
    // `match`
    REGION_KIND_MATCH = 1,
    // `each`
    REGION_KIND_EACH = 2,
};

// `RenderPolicy` vocabulary; the wire ordinal is the index.
enum render_policy : uint8_t {
    // `client`
    RENDER_POLICY_CLIENT = 0,
    // `build`
    RENDER_POLICY_BUILD = 1,
    // `cached`
    RENDER_POLICY_CACHED = 2,
    // `request`
    RENDER_POLICY_REQUEST = 3,
};

// `RouteParamKind` vocabulary; the wire ordinal is the index.
enum route_param_kind : uint8_t {
    // `text`
    ROUTE_PARAM_KIND_TEXT = 0,
    // `safe-uint`
    ROUTE_PARAM_KIND_SAFE_UINT = 1,
    // `safe-int`
    ROUTE_PARAM_KIND_SAFE_INT = 2,
    // `bool`
    ROUTE_PARAM_KIND_BOOL = 3,
    // `enum`
    ROUTE_PARAM_KIND_ENUM = 4,
};

// `RoutePresentation` vocabulary; the wire ordinal is the index.
enum route_presentation : uint8_t {
    // `push`
    ROUTE_PRESENTATION_PUSH = 0,
    // `sheet`
    ROUTE_PRESENTATION_SHEET = 1,
    // `full-screen`
    ROUTE_PRESENTATION_FULL_SCREEN = 2,
    // `modal-on-compact`
    ROUTE_PRESENTATION_MODAL_ON_COMPACT = 3,
};

// `StackMemberKind` vocabulary; the wire ordinal is the index.
enum stack_member_kind : uint8_t {
    // `family`
    STACK_MEMBER_KIND_FAMILY = 0,
    // `system-ui`
    STACK_MEMBER_KIND_SYSTEM_UI = 1,
    // `ui-sans-serif`
    STACK_MEMBER_KIND_UI_SANS_SERIF = 2,
    // `sans-serif`
    STACK_MEMBER_KIND_SANS_SERIF = 3,
    // `ui-serif`
    STACK_MEMBER_KIND_UI_SERIF = 4,
    // `serif`
    STACK_MEMBER_KIND_SERIF = 5,
    // `ui-monospace`
    STACK_MEMBER_KIND_UI_MONOSPACE = 6,
    // `monospace`
    STACK_MEMBER_KIND_MONOSPACE = 7,
    // `ui-rounded`
    STACK_MEMBER_KIND_UI_ROUNDED = 8,
};

// `SurfaceArgsMode` vocabulary; the wire ordinal is the index.
enum surface_args_mode : uint8_t {
    // `named`
    SURFACE_ARGS_MODE_NAMED = 0,
    // `positional`
    SURFACE_ARGS_MODE_POSITIONAL = 1,
};

// `TypeKind` vocabulary; the wire ordinal is the index.
enum type_kind : uint8_t {
    // `number`
    TYPE_KIND_NUMBER = 0,
    // `bool`
    TYPE_KIND_BOOL = 1,
    // `string`
    TYPE_KIND_STRING = 2,
    // `unit`
    TYPE_KIND_UNIT = 3,
    // `option`
    TYPE_KIND_OPTION = 4,
    // `list`
    TYPE_KIND_LIST = 5,
    // `record`
    TYPE_KIND_RECORD = 6,
};

// `Stdlib` vocabulary; the wire ordinal is the index.
enum stdlib : uint8_t {
    // `performanceNow`
    STDLIB_PERFORMANCE_NOW = 0,
    // `formatTime`
    STDLIB_FORMAT_TIME = 1,
    // `length`
    STDLIB_LENGTH = 2,
    // `isEmpty`
    STDLIB_IS_EMPTY = 3,
    // `toString`
    STDLIB_TO_STRING = 4,
    // `floor`
    STDLIB_FLOOR = 5,
    // `max`
    STDLIB_MAX = 6,
    // `min`
    STDLIB_MIN = 7,
    // `open`
    STDLIB_OPEN = 8,
    // `push`
    STDLIB_PUSH = 9,
    // `replace`
    STDLIB_REPLACE = 10,
    // `back`
    STDLIB_BACK = 11,
    // `select`
    STDLIB_SELECT = 12,
    // `go`
    STDLIB_GO = 13,
    // `reset`
    STDLIB_RESET = 14,
    // `stack`
    STDLIB_STACK = 15,
    // `top`
    STDLIB_TOP = 16,
    // `depth`
    STDLIB_DEPTH = 17,
    // `params`
    STDLIB_PARAMS = 18,
    // `searchParam`
    STDLIB_SEARCH_PARAM = 19,
    // `encodeURIComponent`
    STDLIB_ENCODE_URI_COMPONENT = 20,
    // `encodeRouteSegment`
    STDLIB_ENCODE_ROUTE_SEGMENT = 21,
    // `includes`
    STDLIB_INCLUDES = 22,
    // `trim`
    STDLIB_TRIM = 23,
    // `first`
    STDLIB_FIRST = 24,
    // `t`
    STDLIB_T = 25,
    // `map`
    STDLIB_MAP = 26,
    // `filter`
    STDLIB_FILTER = 27,
    // `join`
    STDLIB_JOIN = 28,
    // `formatDate`
    STDLIB_FORMAT_DATE = 29,
    // `formatNumber`
    STDLIB_FORMAT_NUMBER = 30,
    // `frame`
    STDLIB_FRAME = 31,
    // `measure`
    STDLIB_MEASURE = 32,
    // `at`
    STDLIB_AT = 33,
    // `startsWith`
    STDLIB_STARTS_WITH = 34,
    // `endsWith`
    STDLIB_ENDS_WITH = 35,
    // `slice`
    STDLIB_SLICE = 36,
    // `replaceAll`
    STDLIB_REPLACE_ALL = 37,
    // `toLowerCase`
    STDLIB_TO_LOWER_CASE = 38,
    // `concat`
    STDLIB_CONCAT = 39,
    // `indexOf`
    STDLIB_INDEX_OF = 40,
    // `split`
    STDLIB_SPLIT = 41,
    // `elementFromPoint`
    STDLIB_ELEMENT_FROM_POINT = 42,
    // `elementsFromPoint`
    STDLIB_ELEMENTS_FROM_POINT = 43,
    // `querySelectorAll`
    STDLIB_QUERY_SELECTOR_ALL = 44,
    // `parseNumber`
    STDLIB_PARSE_NUMBER = 45,
    // `ceil`
    STDLIB_CEIL = 46,
    // `round`
    STDLIB_ROUND = 47,
    // `calendarDiff`
    STDLIB_CALENDAR_DIFF = 48,
    // `toFixed`
    STDLIB_TO_FIXED = 49,
    // `formatDecimal`
    STDLIB_FORMAT_DECIMAL = 50,
    // `formatDay`
    STDLIB_FORMAT_DAY = 51,
    // `sin`
    STDLIB_SIN = 52,
    // `cos`
    STDLIB_COS = 53,
    // `sum`
    STDLIB_SUM = 54,
    // `sortBy`
    STDLIB_SORT_BY = 55,
    // `toUpperCase`
    STDLIB_TO_UPPER_CASE = 56,
    // `range`
    STDLIB_RANGE = 57,
    // `flat`
    STDLIB_FLAT = 58,
    // `rangeFrame`
    STDLIB_RANGE_FRAME = 59,
    // `sharedFiles`
    STDLIB_SHARED_FILES = 60,
    // `fragment`
    STDLIB_FRAGMENT = 61,
    // `escapeHtml`
    STDLIB_ESCAPE_HTML = 62,
    // `calendarAdd`
    STDLIB_CALENDAR_ADD = 63,
    // `utcOffsetAt`
    STDLIB_UTC_OFFSET_AT = 64,
    // `sqrt`
    STDLIB_SQRT = 65,
    // `cbrt`
    STDLIB_CBRT = 66,
    // `atan2`
    STDLIB_ATAN2 = 67,
    // `exp`
    STDLIB_EXP = 68,
    // `log`
    STDLIB_LOG = 69,
    // `pow`
    STDLIB_POW = 70,
    // `formatShortcut`
    STDLIB_FORMAT_SHORTCUT = 71,
    // `firstGraphemes`
    STDLIB_FIRST_GRAPHEMES = 72,
    // `formatDateRange`
    STDLIB_FORMAT_DATE_RANGE = 73,
    // `scrollMetrics`
    STDLIB_SCROLL_METRICS = 74,
    // `timestampAt`
    STDLIB_TIMESTAMP_AT = 75,
    // `formatDuration`
    STDLIB_FORMAT_DURATION = 76,
    // `relativeTime`
    STDLIB_RELATIVE_TIME = 77,
    // `canonicalLocale`
    STDLIB_CANONICAL_LOCALE = 78,
    // `langOf`
    STDLIB_LANG_OF = 79,
    // `normalize`
    STDLIB_NORMALIZE = 80,
    // `foldAccents`
    STDLIB_FOLD_ACCENTS = 81,
    // `graphemes`
    STDLIB_GRAPHEMES = 82,
    // `isIdeographic`
    STDLIB_IS_IDEOGRAPHIC = 83,
};

enum stdlib_default_kind : uint8_t {
    STDLIB_DEFAULT_NUMBER,
    STDLIB_DEFAULT_STR,
};
// The constant a trailing optional parameter takes when a call omits it (LLP 1088 D2): a number,
// or for a literal choice one of the choices or the empty string, which no call can write (LLP
// 1116 D8).
struct stdlib_default {
    enum stdlib_default_kind kind;
    union {
        // A number constant.
        double number;
        // A string constant.
        struct slice str;
    };
};

// The expression VM's opcodes; the wire byte is the index.
enum opcode : uint8_t {
    // `Number` ["f64"]
    OPCODE_NUMBER = 0,
    // `Bool` ["u8"]
    OPCODE_BOOL = 1,
    // `Str` ["str"]
    OPCODE_STR = 2,
    // `None` []
    OPCODE_NONE = 3,
    // `Unit` []
    OPCODE_UNIT = 4,
    // `Some` []
    OPCODE_SOME = 5,
    // `LoadSlot` ["idx:slots"]
    OPCODE_LOAD_SLOT = 6,
    // `LoadDerive` ["idx:derives"]
    OPCODE_LOAD_DERIVE = 7,
    // `LoadResource` ["idx:resources"]
    OPCODE_LOAD_RESOURCE = 8,
    // `LoadParam` ["u16"]
    OPCODE_LOAD_PARAM = 9,
    // `LoadItem` ["u16"]
    OPCODE_LOAD_ITEM = 10,
    // `LoadBound` ["u16"]
    OPCODE_LOAD_BOUND = 11,
    // `Field` ["u16"]
    OPCODE_FIELD = 12,
    // `Record` ["idx:types"]
    OPCODE_RECORD = 13,
    // `List` ["u32"]
    OPCODE_LIST = 14,
    // `Add` []
    OPCODE_ADD = 15,
    // `Sub` []
    OPCODE_SUB = 16,
    // `Mul` []
    OPCODE_MUL = 17,
    // `Div` []
    OPCODE_DIV = 18,
    // `Rem` []
    OPCODE_REM = 19,
    // `Neg` []
    OPCODE_NEG = 20,
    // `Eq` []
    OPCODE_EQ = 21,
    // `Ne` []
    OPCODE_NE = 22,
    // `Lt` []
    OPCODE_LT = 23,
    // `Le` []
    OPCODE_LE = 24,
    // `Gt` []
    OPCODE_GT = 25,
    // `Ge` []
    OPCODE_GE = 26,
    // `Not` []
    OPCODE_NOT = 27,
    // `Concat` []
    OPCODE_CONCAT = 28,
    // `Jump` ["u32"]
    OPCODE_JUMP = 29,
    // `JumpIfFalse` ["u32"]
    OPCODE_JUMP_IF_FALSE = 30,
    // `JumpIfNone` ["u32"]
    OPCODE_JUMP_IF_NONE = 31,
    // `Unwrap` []
    OPCODE_UNWRAP = 32,
    // `Call` ["enum:Stdlib"]
    OPCODE_CALL = 33,
    // `StoreSlot` ["idx:slots"]
    OPCODE_STORE_SLOT = 34,
    // `Command` ["str", "u16"]
    OPCODE_COMMAND = 35,
    // `Pop` []
    OPCODE_POP = 36,
    // `BindLocal` []
    OPCODE_BIND_LOCAL = 37,
    // `LoadLocal` ["u16"]
    OPCODE_LOAD_LOCAL = 38,
    // `DropLocal` []
    OPCODE_DROP_LOCAL = 39,
    // `Return` []
    OPCODE_RETURN = 40,
    // `Send` ["idx:mutations", "str", "u16"]
    OPCODE_SEND = 41,
    // `Refresh` ["idx:resources"]
    OPCODE_REFRESH = 42,
    // `PendingResource` ["idx:resources"]
    OPCODE_PENDING_RESOURCE = 43,
    // `PendingMutation` ["idx:mutations"]
    OPCODE_PENDING_MUTATION = 44,
    // `FailedResource` ["idx:resources"]
    OPCODE_FAILED_RESOURCE = 45,
    // `NativeProps` ["u32"]
    OPCODE_NATIVE_PROPS = 46,
    // `LoadIndex` ["u16"]
    OPCODE_LOAD_INDEX = 47,
    // `Map` ["u32"]
    OPCODE_MAP = 48,
    // `Filter` ["u32"]
    OPCODE_FILTER = 49,
    // `FailureResource` ["idx:resources"]
    OPCODE_FAILURE_RESOURCE = 50,
    // `FailedMutation` ["idx:mutations"]
    OPCODE_FAILED_MUTATION = 51,
    // `FailureMutation` ["idx:mutations"]
    OPCODE_FAILURE_MUTATION = 52,
    // `CurrentResource` ["idx:resources"]
    OPCODE_CURRENT_RESOURCE = 53,
    // `MoreResource` ["idx:resources"]
    OPCODE_MORE_RESOURCE = 54,
    // `RetryResource` ["idx:resources"]
    OPCODE_RETRY_RESOURCE = 55,
    // `HasMoreResource` ["idx:resources"]
    OPCODE_HAS_MORE_RESOURCE = 56,
    // `CappedResource` ["idx:resources"]
    OPCODE_CAPPED_RESOURCE = 57,
    // `PendingMoreResource` ["idx:resources"]
    OPCODE_PENDING_MORE_RESOURCE = 58,
    // `FailedMoreResource` ["idx:resources"]
    OPCODE_FAILED_MORE_RESOURCE = 59,
    // `FailureMoreResource` ["idx:resources"]
    OPCODE_FAILURE_MORE_RESOURCE = 60,
    // `CallActionProp` ["idx:actions", "u16"]
    OPCODE_CALL_ACTION_PROP = 61,
    // `CallFn` ["idx:functions"]
    OPCODE_CALL_FN = 62,
    // `CountScalars` []
    OPCODE_COUNT_SCALARS = 63,
    // `SendKey` ["idx:mutations"]
    OPCODE_SEND_KEY = 64,
    // `PendingKey` ["idx:mutations"]
    OPCODE_PENDING_KEY = 65,
};

enum generated_operand_kind : uint8_t {
    GENERATED_OPERAND_U8,
    GENERATED_OPERAND_U16,
    GENERATED_OPERAND_U32,
    GENERATED_OPERAND_F64,
    GENERATED_OPERAND_STR,
    GENERATED_OPERAND_ENUM,
    GENERATED_OPERAND_IDX,
};
// One operand's layout.
struct generated_operand {
    enum generated_operand_kind kind;
    union {
        struct slice enum_;
        struct slice idx;
    };
};

enum rows_ids_kind : uint8_t {
    ROWS_IDS_U8,
    ROWS_IDS_U16,
};
struct rows_ids {
    enum rows_ids_kind kind;
    union {
        struct u8_list u8;
        struct u16_list u16;
    };
};

enum ids_buf_kind : uint8_t {
    IDS_BUF_NONE,
    IDS_BUF_U8,
    IDS_BUF_U16,
};
struct ids_buf {
    enum ids_buf_kind kind;
    union {
        struct u8_list u8;
        struct u16_list u16;
    };
};

struct bindings_row_list {
    struct bindings_row *at;
    uint32_t count, room;
};

struct rows_bindings {
    size_t count;
    size_t limit;
    size_t max_slots;
    struct bindings_row_list values;
    struct ids_buf ids;
    struct u16_list slots;
};

struct bindings_row_size_pair_option_list {
    struct bindings_row_size_pair_option *at;
    uint32_t count, room;
};

// Scratch facts for one pass over an immutable plan. Flat binding tables can repeat hot rows even
// when their full dictionary would be too large.
struct binding_cache_size {
    struct bindings_row_size_pair_option_list value;
};

// Validated row index into `types`.
struct types_id {
    uint32_t value;
};

// Validated contiguous run of `fields` rows.
struct fields_range {
    uint32_t start;
    uint32_t len;
};

// Interned string index.
struct str_id {
    uint32_t value;
};

// One `types` row.
struct types_row {
    // `kind`
    enum type_kind kind;
    // `elem`
    struct u32_option elem;
    // `fields`
    struct fields_range fields;
    // `name`
    struct str_id name;
};

// Validated row index into `fields`.
struct fields_id {
    uint32_t value;
};

// One `fields` row.
struct fields_row {
    // `name`
    struct str_id name;
    // `ty`
    uint32_t ty;
};

// Validated row index into `faces`.
struct faces_id {
    uint32_t value;
};

// Validated contiguous run of `faces` rows.
struct faces_range {
    uint32_t start;
    uint32_t len;
};

// One `faces` row.
struct faces_row {
    // `source`
    struct str_id source;
    // `weight`
    uint16_t weight;
    // `weight_max`
    uint16_t weight_max;
    // `stretch_min`
    uint16_t stretch_min;
    // `stretch_max`
    uint16_t stretch_max;
    // `italic`
    bool italic;
};

// Validated row index into `families`.
struct families_id {
    uint32_t value;
};

// One `families` row.
struct families_row {
    // `name`
    struct str_id name;
    // `faces`
    struct faces_range faces;
};

// Validated row index into `stacks`.
struct stacks_id {
    uint32_t value;
};

// Validated contiguous run of `stack_members` rows.
struct stack_members_range {
    uint32_t start;
    uint32_t len;
};

// One `stacks` row.
struct stacks_row {
    // `members`
    struct stack_members_range members;
};

// Validated row index into `stack_members`.
struct stack_members_id {
    uint32_t value;
};

// One `stack_members` row.
struct stack_members_row {
    // `kind`
    enum stack_member_kind kind;
    // `family`
    struct u32_option family;
};

// Validated row index into `slots`.
struct slots_id {
    uint32_t value;
};

// Validated contiguous run of `slots` rows.
struct slots_range {
    uint32_t start;
    uint32_t len;
};

// A bytecode range in the code pool.
struct plan_code {
    // Byte offset.
    uint32_t offset;
    // Byte length.
    uint32_t len;
};

// One `slots` row.
struct slots_row {
    // `name`
    struct str_id name;
    // `ty`
    uint32_t ty;
    // `init`
    struct plan_code init;
    // `owner`
    struct u32_option owner;
    // `late`
    bool late;
    // `persist`
    bool persist;
};

// Validated row index into `derives`.
struct derives_id {
    uint32_t value;
};

// Validated contiguous run of `derives` rows.
struct derives_range {
    uint32_t start;
    uint32_t len;
};

// One `derives` row.
struct derives_row {
    // `name`
    struct str_id name;
    // `ty`
    uint32_t ty;
    // `body`
    struct plan_code body;
    // `owner`
    struct u32_option owner;
    // `unsettled`
    bool unsettled;
};

// Validated row index into `resources`.
struct resources_id {
    uint32_t value;
};

// Validated contiguous run of `args` rows.
struct args_range {
    uint32_t start;
    uint32_t len;
};

// A byte range in the data pool.
struct bytes {
    // Byte offset.
    uint32_t offset;
    // Byte length.
    uint32_t len;
};

// One `resources` row.
struct resources_row {
    // `name`
    struct str_id name;
    // `source`
    struct str_id source;
    // `args`
    struct args_range args;
    // `context`
    uint16_t context;
    // `ty`
    uint32_t ty;
    // `initial`
    struct bytes initial;
    // `initial_args`
    struct bytes initial_args;
    // `reader`
    bool reader;
    // `placeholder`
    struct u32_option placeholder;
    // `placeholder_value`
    struct bytes placeholder_value;
    // `each`
    struct args_range each;
    // `transient`
    bool transient;
    // `keep`
    bool keep;
    // `gate`
    struct args_range gate;
};

// Validated row index into `mutations`.
struct mutations_id {
    uint32_t value;
};

// Validated contiguous run of `mutation_refreshes` rows.
struct mutation_refreshes_range {
    uint32_t start;
    uint32_t len;
};

// One `mutations` row.
struct mutations_row {
    // `name`
    struct str_id name;
    // `slot`
    uint32_t slot;
    // `ty`
    uint32_t ty;
    // `refreshes`
    struct mutation_refreshes_range refreshes;
    // `then`
    struct u32_option then;
    // `mode`
    enum generated_mutation_mode mode;
};

// Validated row index into `mutation_refreshes`.
struct mutation_refreshes_id {
    uint32_t value;
};

// One `mutation_refreshes` row.
struct mutation_refreshes_row {
    // `resource`
    uint32_t resource;
};

// Validated row index into `args`.
struct args_id {
    uint32_t value;
};

// One `args` row.
struct args_row {
    // `expr`
    struct plan_code expr;
};

// Validated row index into `sources`.
struct sources_id {
    uint32_t value;
};

// Validated contiguous run of `source_params` rows.
struct source_params_range {
    uint32_t start;
    uint32_t len;
};

// One `sources` row.
struct sources_row {
    // `name`
    struct str_id name;
    // `params`
    struct source_params_range params;
    // `ty`
    uint32_t ty;
};

// One `modules` row.
struct modules_row {
    // `source`
    uint32_t source;
    // `extension`
    struct str_id extension;
    // `package`
    struct str_id package;
    // `declared`
    struct str_id declared;
    // `send`
    bool send;
    // `live`
    bool live;
    // `request`
    struct str_id request;
    // `sync`
    struct str_id sync;
    // `substitute`
    struct str_id substitute;
};

// Validated contiguous run of `fetch_parts` rows.
struct fetch_parts_range {
    uint32_t start;
    uint32_t len;
};

// One `fetch_parts` row.
struct fetch_parts_row {
    // `name`
    struct str_id name;
    // `value`
    struct str_id value;
};

// Validated row index into `fetches`.
struct fetches_id {
    uint32_t value;
};

// One `fetches` row.
struct fetches_row {
    // `source`
    uint32_t source;
    // `method`
    struct str_id method;
    // `url`
    struct str_id url;
    // `origin`
    struct str_id origin;
    // `params`
    struct fetch_parts_range params;
    // `headers`
    struct fetch_parts_range headers;
    // `body`
    struct str_id body;
    // `document`
    struct str_id document;
    // `pointer`
    struct str_id pointer;
};

// One `module_events` row.
struct module_events_row {
    // `extension`
    struct str_id extension;
    // `package`
    struct str_id package;
    // `declared`
    struct str_id declared;
    // `action`
    uint32_t action;
    // `raised`
    struct str_id raised;
    // `hold`
    uint32_t hold;
    // `budget`
    uint32_t budget;
};

// One `tools` row.
struct tools_row {
    // `name`
    struct str_id name;
    // `consequence`
    struct str_id consequence;
    // `additive`
    bool additive;
    // `idempotent`
    bool idempotent;
    // `closed`
    bool closed;
    // `description`
    struct str_id description;
    // `action`
    uint32_t action;
    // `returns`
    struct u32_option returns;
    // `fails`
    struct u32_option fails;
    // `available`
    struct u32_option available;
    // `face`
    struct str_id face;
};

// Validated row index into `source_params`.
struct source_params_id {
    uint32_t value;
};

// One `source_params` row.
struct source_params_row {
    // `ty`
    uint32_t ty;
};

// Validated row index into `actions`.
struct actions_id {
    uint32_t value;
};

// Validated contiguous run of `actions` rows.
struct actions_range {
    uint32_t start;
    uint32_t len;
};

// Validated contiguous run of `params` rows.
struct params_range {
    uint32_t start;
    uint32_t len;
};

// Validated contiguous run of `writes` rows.
struct writes_range {
    uint32_t start;
    uint32_t len;
};

// One `actions` row.
struct actions_row {
    // `name`
    struct str_id name;
    // `params`
    struct params_range params;
    // `writes`
    struct writes_range writes;
    // `body`
    struct plan_code body;
};

// Validated row index into `params`.
struct params_id {
    uint32_t value;
};

// One `params` row.
struct params_row {
    // `name`
    struct str_id name;
    // `ty`
    uint32_t ty;
};

// Validated row index into `writes`.
struct writes_id {
    uint32_t value;
};

// One `writes` row.
struct writes_row {
    // `slot`
    uint32_t slot;
};

// Validated row index into `timers`.
struct timers_id {
    uint32_t value;
};

// Validated contiguous run of `timers` rows.
struct timers_range {
    uint32_t start;
    uint32_t len;
};

// One `timers` row.
struct timers_row {
    // `change`
    bool change;
    // `wait`
    uint8_t wait;
    // `max_ms`
    uint32_t max_ms;
    // `tolerance_ms`
    uint32_t tolerance_ms;
    // `interval_ms`
    uint32_t interval_ms;
    // `action`
    uint32_t action;
    // `once`
    bool once;
    // `frame`
    bool frame;
    // `name`
    struct str_id name;
    // `gated`
    bool gated;
    // `gate`
    struct plan_code gate;
    // `keyed`
    bool keyed;
    // `key`
    struct plan_code key;
};

// Validated row index into `sequences`.
struct sequences_id {
    uint32_t value;
};

// One `sequences` row.
struct sequences_row {
    // `name`
    struct str_id name;
    // `gated`
    bool gated;
    // `gate`
    struct plan_code gate;
    // `keyed`
    bool keyed;
    // `key`
    struct plan_code key;
    // `tracks`
    struct plan_code tracks;
    // `bpm`
    struct plan_code bpm;
    // `from`
    struct plan_code from;
    // `count_in`
    struct plan_code count_in;
    // `clock`
    struct plan_code clock;
    // `clock_out`
    struct plan_code clock_out;
    // `ended`
    struct u32_option ended;
};

// Validated row index into `regions`.
struct regions_id {
    uint32_t value;
};

// Validated contiguous run of `arms` rows.
struct arms_range {
    uint32_t start;
    uint32_t len;
};

// One `regions` row.
struct regions_row {
    // `kind`
    enum region_kind kind;
    // `parent`
    struct u32_option parent;
    // `arm`
    struct u32_option arm;
    // `order`
    uint32_t order;
    // `subject`
    struct plan_code subject;
    // `key`
    struct plan_code key;
    // `arms`
    struct arms_range arms;
};

// Validated row index into `arms`.
struct arms_id {
    uint32_t value;
};

// One `arms` row.
struct arms_row {
    // `region`
    uint32_t region;
};

// Validated row index into `surface_args`.
struct surface_args_id {
    uint32_t value;
};

// Validated contiguous run of `surface_args` rows.
struct surface_args_range {
    uint32_t start;
    uint32_t len;
};

// One `surface_args` row.
struct surface_args_row {
    // `name`
    struct str_id name;
    // `expr`
    struct plan_code expr;
};

// Validated row index into `surfaces`.
struct surfaces_id {
    uint32_t value;
};

// One `surfaces` row.
struct surfaces_row {
    // `mode`
    enum surface_args_mode mode;
    // `name`
    struct str_id name;
    // `args`
    struct surface_args_range args;
};

// Validated row index into `nodes`.
struct nodes_id {
    uint32_t value;
};

// Validated contiguous run of `bindings` rows.
struct bindings_range {
    uint32_t start;
    uint32_t len;
};

// Validated contiguous run of `handlers` rows.
struct handlers_range {
    uint32_t start;
    uint32_t len;
};

// One `nodes` row.
struct nodes_row {
    // `node_type`
    uint8_t node_type;
    // `parent`
    struct u32_option parent;
    // `arm`
    struct u32_option arm;
    // `order`
    uint32_t order;
    // `bindings`
    struct bindings_range bindings;
    // `handlers`
    struct handlers_range handlers;
    // `surface`
    struct u32_option surface;
};

// One `activity_slots` row.
struct activity_slots_row {
    // `name`
    struct str_id name;
    // `root`
    uint32_t root;
};

// Validated row index into `bindings`.
struct bindings_id {
    uint32_t value;
};

// One `bindings` row.
struct bindings_row {
    // `kind`
    enum binding_kind kind;
    // `id`
    uint16_t id;
    // `expr`
    struct plan_code expr;
    // `written`
    bool written;
};

// One `looks` row.
struct looks_row {
    // `node`
    uint32_t node;
    // `state`
    uint8_t state;
    // `bindings`
    struct bindings_range bindings;
};

// Validated row index into `handlers`.
struct handlers_id {
    uint32_t value;
};

// One `handlers` row.
struct handlers_row {
    // `event`
    enum event_kind event;
    // `action`
    uint32_t action;
    // `args`
    struct args_range args;
};

// Validated row index into `routes`.
struct routes_id {
    uint32_t value;
};

// One `routes` row.
struct routes_row {
    // `name`
    struct str_id name;
    // `pattern`
    struct str_id pattern;
    // `parent`
    struct u32_option parent;
    // `tab`
    bool tab;
    // `notfound`
    bool notfound;
    // `render`
    enum render_policy render;
    // `activate`
    enum activate_policy activate;
    // `paint`
    enum paint_policy paint;
    // `pages`
    struct str_id pages;
    // `pages_args`
    struct bytes pages_args;
    // `presentation`
    enum route_presentation presentation;
    // `detents`
    struct str_id detents;
};

// Validated row index into `keyframes`.
struct keyframes_id {
    uint32_t value;
};

// One `keyframes` row.
struct keyframes_row {
    // `name`
    struct str_id name;
    // `css`
    struct str_id css;
};

// One `sounds` row.
struct sounds_row {
    // `src`
    struct str_id src;
    // `frames`
    uint32_t frames;
    // `rate`
    uint32_t rate;
    // `channels`
    uint8_t channels;
    // `digest`
    struct str_id digest;
};

// Validated row index into `profiles`.
struct profiles_id {
    uint32_t value;
};

// One `profiles` row.
struct profiles_row {
    // `name`
    struct str_id name;
    // `src`
    struct str_id src;
    // `intent`
    struct str_id intent;
};

// Validated row index into `theme`.
struct theme_id {
    uint32_t value;
};

// Validated contiguous run of `theme_slices` rows.
struct theme_slices_range {
    uint32_t start;
    uint32_t len;
};

// One `theme` row.
struct theme_row {
    // `name`
    struct str_id name;
    // `role`
    struct str_id role;
    // `value`
    struct str_id value;
    // `kind`
    uint8_t kind;
    // `slices`
    struct theme_slices_range slices;
};

// One `theme_slices` row.
struct theme_slices_row {
    // `value`
    struct str_id value;
};

// One `axes` row.
struct axes_row {
    // `name`
    struct str_id name;
    // `values`
    struct str_id values;
};

// An `icons` row's `path` (LLP 1121 stage 14 C2): an interned string on the wire, as any `str`
// field (format.json and its digest are unchanged), but no `StrId`, so `plan.str()` and the
// string pool don't take it. An even-odd icon's path starts `evenodd:`, which only
// `exact_schema::Icon` strips; its one method (below) is the one way out, called by
// `exact_core_plan::icons::icon_of` alone (a guard test holds that).
//
// Every way a row's path could be read as a string fails to compile. A sibling field reads as
// written:
//
// ```
// fn read(plan: &exact_plan::Plan) {
//     let rows = &plan.icons;
//     for glyph in rows {
//         let _ = plan.str(glyph.sf);
//     }
// }
// ```
//
// Through a binding the table hands out:
//
// ```compile_fail
// fn read(plan: &exact_plan::Plan) {
//     let rows = &plan.icons;
//     for glyph in rows {
//         let _ = plan.str(glyph.path);
//     }
// }
// ```
//
// Parenthesised:
//
// ```compile_fail
// fn read(plan: &exact_plan::Plan, row: &exact_plan::IconsRow) {
//     let _ = plan.str((row).path);
// }
// ```
//
// Destructured, its id taken out:
//
// ```compile_fail
// fn read(plan: &exact_plan::Plan, row: &exact_plan::IconsRow) {
//     let exact_plan::IconsRow { path,.. } = row.clone();
//     let _ = plan.strings.get(path.0 as usize);
// }
// ```
//
// Nor by printing it:
//
// ```
// let mut b = exact_plan::builder::PlanBuilder::new(0, 0);
// b.icon("icon.a", "", "0 0 24 24", "M0 0h1Z", "icons/a.svg");
// let plan = b.finish().unwrap();
// assert_eq!(format!("{:?}", plan.icons[0].path), "IconPathId(..)");
// ```
//
// Nor hashed or ordered (no `Hash`, `Ord`: they would hand its index to a hasher or a comparison;
// C2, the last gaps):
//
// ```compile_fail
// use std::hash::{Hash, Hasher};
// fn index(row: &exact_plan::IconsRow) -> u64 {
//     let mut h = std::collections::hash_map::DefaultHasher::new();
//     row.path.hash(&mut h);
//     h.finish()
// }
// ```
//
// ```compile_fail
// fn order(a: &exact_plan::IconsRow, b: &exact_plan::IconsRow) -> bool {
//     a.path < b.path
// }
// ```
struct icon_path_id {
    uint32_t value;
};

// One `icons` row.
struct icons_row {
    // `name`
    struct str_id name;
    // `sf`
    struct str_id sf;
    // `view_box`
    struct str_id view_box;
    // `path`
    struct icon_path_id path;
    // `svg`
    struct str_id svg;
};

// One `hatches` row.
struct hatches_row {
    // `word`
    struct str_id word;
    // `platforms`
    uint16_t platforms;
};

// One `views` row.
struct views_row {
    // `tag`
    struct str_id tag;
    // `extension`
    struct str_id extension;
    // `package`
    struct str_id package;
    // `displayed`
    bool displayed;
    // `binds`
    struct str_id binds;
    // `agent`
    struct str_id agent;
};

// Validated contiguous run of `texts` rows.
struct texts_range {
    uint32_t start;
    uint32_t len;
};

// One `texts` row.
struct texts_row {
    // `key`
    struct str_id key;
    // `text`
    struct str_id text;
};

// Validated row index into `locales`.
struct locales_id {
    uint32_t value;
};

// One `locales` row.
struct locales_row {
    // `name`
    struct str_id name;
    // `rtl`
    bool rtl;
    // `format`
    struct str_id format;
    // `texts`
    struct texts_range texts;
};

// One `query_params` row.
struct query_params_row {
    // `name`
    struct str_id name;
};

// One `list_maxima` row.
struct list_maxima_row {
    // `maximum`
    uint32_t maximum;
};

// Validated row index into `component_defs`.
struct component_defs_id {
    uint32_t value;
};

// One `component_defs` row.
struct component_defs_row {
    // `name`
    struct str_id name;
    // `arm`
    uint32_t arm;
    // `props`
    struct derives_range props;
};

// Validated row index into `component_uses`.
struct component_uses_id {
    uint32_t value;
};

// One `component_uses` row.
struct component_uses_row {
    // `def`
    uint32_t def;
    // `parent`
    struct u32_option parent;
    // `arm`
    struct u32_option arm;
    // `order`
    uint32_t order;
    // `args`
    struct args_range args;
};

// Validated row index into `route_params`.
struct route_params_id {
    uint32_t value;
};

// One `route_params` row.
struct route_params_row {
    // `route`
    uint32_t route;
    // `name`
    struct str_id name;
    // `is_query`
    bool is_query;
    // `kind`
    enum route_param_kind kind;
    // `identity`
    bool identity;
    // `required`
    bool required;
    // `default_value`
    struct str_id default_value;
    // `enum_values`
    struct str_id enum_values;
};

// Validated row index into `redirects`.
struct redirects_id {
    uint32_t value;
};

// One `redirects` row.
struct redirects_row {
    // `from_pattern`
    struct str_id from_pattern;
    // `to_route`
    uint32_t to_route;
    // `param_map`
    struct str_id param_map;
    // `status`
    uint32_t status;
};

// Validated row index into `route_guards`.
struct route_guards_id {
    uint32_t value;
};

// One `route_guards` row.
struct route_guards_row {
    // `route`
    uint32_t route;
    // `predicate`
    struct plan_code predicate;
    // `redirect_to`
    uint32_t redirect_to;
    // `slot_name`
    struct str_id slot_name;
    // `resources`
    struct str_id resources;
    // `pending_component`
    struct str_id pending_component;
    // `hold_slot`
    struct u32_option hold_slot;
};

// Validated row index into `route_splits`.
struct route_splits_id {
    uint32_t value;
};

// One `route_splits` row.
struct route_splits_row {
    // `route`
    uint32_t route;
    // `width`
    uint32_t width;
    // `min_width`
    uint32_t min_width;
    // `min_pane`
    uint32_t min_pane;
    // `max_pane`
    uint32_t max_pane;
};

// Validated row index into `route_windows`.
struct route_windows_id {
    uint32_t value;
};

// One `route_windows` row.
struct route_windows_row {
    // `route`
    uint32_t route;
    // `policy`
    uint32_t policy;
};

// Validated row index into `component_def_frames`.
struct component_def_frames_id {
    uint32_t value;
};

// One `component_def_frames` row.
struct component_def_frames_row {
    // `def`
    uint32_t def;
    // `slots`
    struct slots_range slots;
    // `action_props`
    struct actions_range action_props;
};

// Validated row index into `component_use_actions`.
struct component_use_actions_id {
    uint32_t value;
};

// Validated contiguous run of `component_use_actions` rows.
struct component_use_actions_range {
    uint32_t start;
    uint32_t len;
};

// One `component_use_actions` row.
struct component_use_actions_row {
    // `target`
    uint32_t target;
    // `curried`
    struct args_range curried;
};

// Validated row index into `component_use_frames`.
struct component_use_frames_id {
    uint32_t value;
};

// One `component_use_frames` row.
struct component_use_frames_row {
    // `use_id`
    uint32_t use_id;
    // `action_args`
    struct component_use_actions_range action_args;
    // `slot_arm`
    struct u32_option slot_arm;
};

// Validated row index into `component_slots`.
struct component_slots_id {
    uint32_t value;
};

// One `component_slots` row.
struct component_slots_row {
    // `def`
    uint32_t def;
    // `parent`
    struct u32_option parent;
    // `arm`
    struct u32_option arm;
    // `order`
    uint32_t order;
};

// One `route_inspectors` row.
struct route_inspectors_row {
    // `route`
    uint32_t route;
};

// One `resource_pages` row.
struct resource_pages_row {
    // `resource`
    uint32_t resource;
    // `cursor_ty`
    uint32_t cursor_ty;
    // `query_key_expr`
    struct plan_code query_key_expr;
    // `next_expr`
    struct plan_code next_expr;
    // `max_pages`
    uint32_t max_pages;
};

// One `mutation_failures` row.
struct mutation_failures_row {
    // `mutation`
    uint32_t mutation;
    // `action`
    uint32_t action;
};

// One `timer_delays` row.
struct timer_delays_row {
    // `timer`
    uint32_t timer;
    // `delay`
    struct plan_code delay;
};

// One `route_sheet_sizes` row.
struct route_sheet_sizes_row {
    // `route`
    uint32_t route;
    // `form`
    bool form;
};

// One `route_sheet_options` row.
struct route_sheet_options_row {
    // `route`
    uint32_t route;
    // `undimmed`
    struct str_id undimmed;
    // `edge_attached`
    bool edge_attached;
    // `scroll_expands`
    uint8_t scroll_expands;
    // `width_follows`
    uint8_t width_follows;
};

// One `refusals` row.
struct refusals_row {
    // `source`
    uint32_t source;
    // `field`
    struct str_id field;
};

// One `component_def_timers` row.
struct component_def_timers_row {
    // `def`
    uint32_t def;
    // `timers`
    struct timers_range timers;
};

// One `field_defaults` row.
struct field_defaults_row {
    // `field`
    uint32_t field;
    // `kind`
    enum type_kind kind;
    // `literal`
    struct str_id literal;
};

// One `visit_inputs` row.
struct visit_inputs_row {
    // `resource`
    uint32_t resource;
    // `slot`
    uint32_t slot;
    // `initial_only`
    bool initial_only;
};

// One `page_targets` row.
struct page_targets_row {
    // `platform`
    struct str_id platform;
};

// Validated row index into `functions`.
struct functions_id {
    uint32_t value;
};

// One `functions` row.
struct functions_row {
    // `arity`
    uint16_t arity;
    // `body`
    struct plan_code body;
};

// One `route_form_widths` row.
struct route_form_widths_row {
    // `route`
    uint32_t route;
    // `width`
    double width;
};

// One `lives` row.
struct lives_row {
    // `source`
    uint32_t source;
};

// One `time_zones` row.
struct time_zones_row {
    // `name`
    struct str_id name;
    // `rules`
    struct bytes rules;
};

// One `timeouts` row.
struct timeouts_row {
    // `source`
    uint32_t source;
    // `ms`
    uint32_t ms;
};

// One `scalar_counts` row.
struct scalar_counts_row {
    char unused;
};

// One `date_styles` row.
struct date_styles_row {
    // `mask`
    uint8_t mask;
};

// One `send_keys` row.
struct send_keys_row {
    // `mutation`
    uint32_t mutation;
    // `ty`
    uint32_t ty;
};

// One `route_results` row.
struct route_results_row {
    // `action`
    uint32_t action;
    // `receiver`
    struct u32_option receiver;
    // `args`
    struct args_range args;
};

// One `dials` row.
struct dials_row {
    // `name`
    struct str_id name;
    // `value`
    uint32_t value;
    // `initial`
    double initial;
};

struct types_row_list {
    struct types_row *at;
    uint32_t count, room;
};

struct fields_row_list {
    struct fields_row *at;
    uint32_t count, room;
};

struct faces_row_list {
    struct faces_row *at;
    uint32_t count, room;
};

struct families_row_list {
    struct families_row *at;
    uint32_t count, room;
};

struct stacks_row_list {
    struct stacks_row *at;
    uint32_t count, room;
};

struct stack_members_row_list {
    struct stack_members_row *at;
    uint32_t count, room;
};

struct slots_row_list {
    struct slots_row *at;
    uint32_t count, room;
};

struct derives_row_list {
    struct derives_row *at;
    uint32_t count, room;
};

struct resources_row_list {
    struct resources_row *at;
    uint32_t count, room;
};

struct mutations_row_list {
    struct mutations_row *at;
    uint32_t count, room;
};

struct mutation_refreshes_row_list {
    struct mutation_refreshes_row *at;
    uint32_t count, room;
};

struct args_row_list {
    struct args_row *at;
    uint32_t count, room;
};

struct sources_row_list {
    struct sources_row *at;
    uint32_t count, room;
};

struct modules_row_list {
    struct modules_row *at;
    uint32_t count, room;
};

struct fetch_parts_row_list {
    struct fetch_parts_row *at;
    uint32_t count, room;
};

struct fetches_row_list {
    struct fetches_row *at;
    uint32_t count, room;
};

struct module_events_row_list {
    struct module_events_row *at;
    uint32_t count, room;
};

struct tools_row_list {
    struct tools_row *at;
    uint32_t count, room;
};

struct source_params_row_list {
    struct source_params_row *at;
    uint32_t count, room;
};

struct actions_row_list {
    struct actions_row *at;
    uint32_t count, room;
};

struct params_row_list {
    struct params_row *at;
    uint32_t count, room;
};

struct writes_row_list {
    struct writes_row *at;
    uint32_t count, room;
};

struct timers_row_list {
    struct timers_row *at;
    uint32_t count, room;
};

struct sequences_row_list {
    struct sequences_row *at;
    uint32_t count, room;
};

struct regions_row_list {
    struct regions_row *at;
    uint32_t count, room;
};

struct arms_row_list {
    struct arms_row *at;
    uint32_t count, room;
};

struct surface_args_row_list {
    struct surface_args_row *at;
    uint32_t count, room;
};

struct surfaces_row_list {
    struct surfaces_row *at;
    uint32_t count, room;
};

struct nodes_row_list {
    struct nodes_row *at;
    uint32_t count, room;
};

struct activity_slots_row_list {
    struct activity_slots_row *at;
    uint32_t count, room;
};

struct looks_row_list {
    struct looks_row *at;
    uint32_t count, room;
};

struct handlers_row_list {
    struct handlers_row *at;
    uint32_t count, room;
};

struct routes_row_list {
    struct routes_row *at;
    uint32_t count, room;
};

struct keyframes_row_list {
    struct keyframes_row *at;
    uint32_t count, room;
};

struct sounds_row_list {
    struct sounds_row *at;
    uint32_t count, room;
};

struct profiles_row_list {
    struct profiles_row *at;
    uint32_t count, room;
};

struct theme_row_list {
    struct theme_row *at;
    uint32_t count, room;
};

struct theme_slices_row_list {
    struct theme_slices_row *at;
    uint32_t count, room;
};

struct axes_row_list {
    struct axes_row *at;
    uint32_t count, room;
};

struct icons_row_list {
    struct icons_row *at;
    uint32_t count, room;
};

struct hatches_row_list {
    struct hatches_row *at;
    uint32_t count, room;
};

struct views_row_list {
    struct views_row *at;
    uint32_t count, room;
};

struct texts_row_list {
    struct texts_row *at;
    uint32_t count, room;
};

struct locales_row_list {
    struct locales_row *at;
    uint32_t count, room;
};

struct query_params_row_list {
    struct query_params_row *at;
    uint32_t count, room;
};

struct list_maxima_row_list {
    struct list_maxima_row *at;
    uint32_t count, room;
};

struct component_defs_row_list {
    struct component_defs_row *at;
    uint32_t count, room;
};

struct component_uses_row_list {
    struct component_uses_row *at;
    uint32_t count, room;
};

struct route_params_row_list {
    struct route_params_row *at;
    uint32_t count, room;
};

struct redirects_row_list {
    struct redirects_row *at;
    uint32_t count, room;
};

struct route_guards_row_list {
    struct route_guards_row *at;
    uint32_t count, room;
};

struct route_splits_row_list {
    struct route_splits_row *at;
    uint32_t count, room;
};

struct route_windows_row_list {
    struct route_windows_row *at;
    uint32_t count, room;
};

struct component_def_frames_row_list {
    struct component_def_frames_row *at;
    uint32_t count, room;
};

struct component_use_actions_row_list {
    struct component_use_actions_row *at;
    uint32_t count, room;
};

struct component_use_frames_row_list {
    struct component_use_frames_row *at;
    uint32_t count, room;
};

struct component_slots_row_list {
    struct component_slots_row *at;
    uint32_t count, room;
};

struct route_inspectors_row_list {
    struct route_inspectors_row *at;
    uint32_t count, room;
};

struct resource_pages_row_list {
    struct resource_pages_row *at;
    uint32_t count, room;
};

struct mutation_failures_row_list {
    struct mutation_failures_row *at;
    uint32_t count, room;
};

struct timer_delays_row_list {
    struct timer_delays_row *at;
    uint32_t count, room;
};

struct route_sheet_sizes_row_list {
    struct route_sheet_sizes_row *at;
    uint32_t count, room;
};

struct route_sheet_options_row_list {
    struct route_sheet_options_row *at;
    uint32_t count, room;
};

struct refusals_row_list {
    struct refusals_row *at;
    uint32_t count, room;
};

struct component_def_timers_row_list {
    struct component_def_timers_row *at;
    uint32_t count, room;
};

struct field_defaults_row_list {
    struct field_defaults_row *at;
    uint32_t count, room;
};

struct visit_inputs_row_list {
    struct visit_inputs_row *at;
    uint32_t count, room;
};

struct page_targets_row_list {
    struct page_targets_row *at;
    uint32_t count, room;
};

struct functions_row_list {
    struct functions_row *at;
    uint32_t count, room;
};

struct route_form_widths_row_list {
    struct route_form_widths_row *at;
    uint32_t count, room;
};

struct lives_row_list {
    struct lives_row *at;
    uint32_t count, room;
};

struct time_zones_row_list {
    struct time_zones_row *at;
    uint32_t count, room;
};

struct timeouts_row_list {
    struct timeouts_row *at;
    uint32_t count, room;
};

struct scalar_counts_row_list {
    struct scalar_counts_row *at;
    uint32_t count, room;
};

struct date_styles_row_list {
    struct date_styles_row *at;
    uint32_t count, room;
};

struct send_keys_row_list {
    struct send_keys_row *at;
    uint32_t count, room;
};

struct route_results_row_list {
    struct route_results_row *at;
    uint32_t count, room;
};

struct dials_row_list {
    struct dials_row *at;
    uint32_t count, room;
};

// A plan: pools plus tables. Constructed by a compiler or decoded from bytes; a decoded plan is
// validated whole before any row is readable.
struct plan {
    // The kernel schema digest the plan's ordinals were emitted against.
    uint64_t kernel_schema_digest;
    // The compiler identity (crate version plus configuration digest).
    uint64_t compiler_identity;
    // Header field `app_id` (declared in format.json's `header`).
    struct slice app_id;
    // Header field `router` (declared in format.json's `header`).
    struct u32_option router;
    // Header field `locale` (declared in format.json's `header`).
    struct u32_option locale;
    // Header field `format` (declared in format.json's `header`).
    struct u32_option format;
    // Header field `snapshot_entry` (declared in format.json's `header`).
    struct slice snapshot_entry;
    // Header field `surface` (declared in format.json's `header`).
    struct slice surface;
    // Header field `snapshot_refresh` (declared in format.json's `header`).
    struct u32_option snapshot_refresh;
    // Interned strings.
    struct slice_list strings;
    // Bytecode pool. Use `code_at` to read a range without expanding the pool.
    struct u8_list code;
    // Data pool (compiled values): borrowed from a static plan's bytes, else owned.
    struct u8_list data;
    // `types` rows.
    struct types_row_list types;
    // `fields` rows.
    struct fields_row_list fields;
    // `faces` rows.
    struct faces_row_list faces;
    // `families` rows.
    struct families_row_list families;
    // `stacks` rows.
    struct stacks_row_list stacks;
    // `stack_members` rows.
    struct stack_members_row_list stack_members;
    // `slots` rows.
    struct slots_row_list slots;
    // `derives` rows.
    struct derives_row_list derives;
    // `resources` rows.
    struct resources_row_list resources;
    // `mutations` rows.
    struct mutations_row_list mutations;
    // `mutation_refreshes` rows.
    struct mutation_refreshes_row_list mutation_refreshes;
    // `args` rows.
    struct args_row_list args;
    // `sources` rows.
    struct sources_row_list sources;
    // `modules` rows.
    struct modules_row_list modules;
    // `fetch_parts` rows.
    struct fetch_parts_row_list fetch_parts;
    // `fetches` rows.
    struct fetches_row_list fetches;
    // `module_events` rows.
    struct module_events_row_list module_events;
    // `tools` rows.
    struct tools_row_list tools;
    // `source_params` rows.
    struct source_params_row_list source_params;
    // `actions` rows.
    struct actions_row_list actions;
    // `params` rows.
    struct params_row_list params;
    // `writes` rows.
    struct writes_row_list writes;
    // `timers` rows.
    struct timers_row_list timers;
    // `sequences` rows.
    struct sequences_row_list sequences;
    // `regions` rows.
    struct regions_row_list regions;
    // `arms` rows.
    struct arms_row_list arms;
    // `surface_args` rows.
    struct surface_args_row_list surface_args;
    // `surfaces` rows.
    struct surfaces_row_list surfaces;
    // `nodes` rows.
    struct nodes_row_list nodes;
    // `activity_slots` rows.
    struct activity_slots_row_list activity_slots;
    // `bindings` rows.
    struct bindings_row_list bindings;
    // `looks` rows.
    struct looks_row_list looks;
    // `handlers` rows.
    struct handlers_row_list handlers;
    // `routes` rows.
    struct routes_row_list routes;
    // `keyframes` rows.
    struct keyframes_row_list keyframes;
    // `sounds` rows.
    struct sounds_row_list sounds;
    // `profiles` rows.
    struct profiles_row_list profiles;
    // `theme` rows.
    struct theme_row_list theme;
    // `theme_slices` rows.
    struct theme_slices_row_list theme_slices;
    // `axes` rows.
    struct axes_row_list axes;
    // `icons` rows.
    struct icons_row_list icons;
    // `hatches` rows.
    struct hatches_row_list hatches;
    // `views` rows.
    struct views_row_list views;
    // `texts` rows.
    struct texts_row_list texts;
    // `locales` rows.
    struct locales_row_list locales;
    // `query_params` rows.
    struct query_params_row_list query_params;
    // `list_maxima` rows.
    struct list_maxima_row_list list_maxima;
    // `component_defs` rows.
    struct component_defs_row_list component_defs;
    // `component_uses` rows.
    struct component_uses_row_list component_uses;
    // `route_params` rows.
    struct route_params_row_list route_params;
    // `redirects` rows.
    struct redirects_row_list redirects;
    // `route_guards` rows.
    struct route_guards_row_list route_guards;
    // `route_splits` rows.
    struct route_splits_row_list route_splits;
    // `route_windows` rows.
    struct route_windows_row_list route_windows;
    // `component_def_frames` rows.
    struct component_def_frames_row_list component_def_frames;
    // `component_use_actions` rows.
    struct component_use_actions_row_list component_use_actions;
    // `component_use_frames` rows.
    struct component_use_frames_row_list component_use_frames;
    // `component_slots` rows.
    struct component_slots_row_list component_slots;
    // `route_inspectors` rows.
    struct route_inspectors_row_list route_inspectors;
    // `resource_pages` rows.
    struct resource_pages_row_list resource_pages;
    // `mutation_failures` rows.
    struct mutation_failures_row_list mutation_failures;
    // `timer_delays` rows.
    struct timer_delays_row_list timer_delays;
    // `route_sheet_sizes` rows.
    struct route_sheet_sizes_row_list route_sheet_sizes;
    // `route_sheet_options` rows.
    struct route_sheet_options_row_list route_sheet_options;
    // `refusals` rows.
    struct refusals_row_list refusals;
    // `component_def_timers` rows.
    struct component_def_timers_row_list component_def_timers;
    // `field_defaults` rows.
    struct field_defaults_row_list field_defaults;
    // `visit_inputs` rows.
    struct visit_inputs_row_list visit_inputs;
    // `page_targets` rows.
    struct page_targets_row_list page_targets;
    // `functions` rows.
    struct functions_row_list functions;
    // `route_form_widths` rows.
    struct route_form_widths_row_list route_form_widths;
    // `lives` rows.
    struct lives_row_list lives;
    // `time_zones` rows.
    struct time_zones_row_list time_zones;
    // `timeouts` rows.
    struct timeouts_row_list timeouts;
    // `scalar_counts` rows.
    struct scalar_counts_row_list scalar_counts;
    // `date_styles` rows.
    struct date_styles_row_list date_styles;
    // `send_keys` rows.
    struct send_keys_row_list send_keys;
    // `route_results` rows.
    struct route_results_row_list route_results;
    // `dials` rows.
    struct dials_row_list dials;
};

// A forward-jump label.
struct label {
    size_t value;
};

enum asm_arg_kind : uint8_t {
    ASM_ARG_U8,
    ASM_ARG_U16,
    ASM_ARG_U32,
    ASM_ARG_F64,
    ASM_ARG_STR,
    ASM_ARG_ENUM,
    ASM_ARG_IDX,
};
// One operand value, matching an `Operand` layout.
struct asm_arg {
    enum asm_arg_kind kind;
    union {
        // A `u8`.
        uint8_t u8;
        // A `u16`.
        uint16_t u16;
        // A `u32`.
        uint32_t u32;
        // An `f64`.
        double f64;
        // A string index.
        struct str_id str;
        // An enum ordinal.
        uint8_t enum_;
        // A row index.
        uint32_t idx;
    };
};

struct opcode_u16_type_kind_triple_list {
    struct opcode_u16_type_kind_triple *at;
    uint32_t count, room;
};

// The body of a function that the compiler wrote in place of a call. It is a note beside the plan
// for a host that writes a repeated body once; the plan's bytes do not carry it.
struct asm_expansion {
    // The offset of its first instruction.
    uint32_t start;
    // The offset after its last instruction.
    uint32_t end;
    // How many locals are in force where it starts. The body's own follow them.
    uint16_t locals;
    // Where the body reads each parameter: a local or an action's parameter, and its type.
    struct opcode_u16_type_kind_triple_list params;
    // The type of the value it leaves.
    enum type_kind result;
};

// A growable little-endian byte buffer.
struct bytes_writer {
    struct u8_list buf;
};

struct asm_expansion_list {
    struct asm_expansion *at;
    uint32_t count, room;
};

// Assembles one code body.
struct asm_ {
    struct bytes_writer w;
    struct u32_option_list labels;
    struct size_size_pair_list patches;
    // The functions expanded in this body, each after the ones inside it.
    struct asm_expansion_list expansions;
};

// One face of a declared family, as `PlanBuilder::font_family` takes it: `@font-face`'s
// descriptors (LLP 1019 D2).
struct builder_face {
    // App-relative TTF/OTF source.
    struct slice source;
    // CSS weights, low and high; one weight is both.
    struct u16_x2 weight;
    // Widths in tenths of a percent, low and high; `[1000, 1000]` is normal.
    struct u16_x2 stretch;
    // Italic, rather than normal.
    bool italic;
};

struct slice_str_id_map {
    struct slice_str_id_map_entry *at;
    uint32_t count, room;
};

struct u8_list_plan_code_map {
    struct u8_list_plan_code_map_entry *at;
    uint32_t count, room;
};

struct value_at_slice_pair_list {
    struct value_at_slice_pair *at;
    uint32_t count, room;
};

struct type_kind_u32_option_u32_u32_str_id_u32_tuple_u32_map {
    struct type_kind_u32_option_u32_u32_str_id_u32_tuple_u32_map_entry *at;
    uint32_t count, room;
};

struct str_id_list_u32_map {
    struct str_id_list_u32_map_entry *at;
    uint32_t count, room;
};

// The start of the first run appended with each content hash.
struct runs {
    struct u64_u32_map value;
};

struct u8_list_asm_expansion_list_map {
    struct u8_list_asm_expansion_list_map_entry *at;
    uint32_t count, room;
};

// A plan under construction.
struct plan_builder {
    struct plan plan;
    struct slice_str_id_map interned;
    // Every code body appended so far, by content: an identical body is shared. Each
    // reference is validated on its own (`check_code`), so a shared body is indistinguishable
    // from a copy to every reader.
    struct u8_list_plan_code_map bodies;
    // The design's values (`theme` rows' and slices'), interned at `finish` after bytecode
    // strings, so a value-only edit keeps bytecode string ids stable. `Plan::structure` sorts
    // the retained strings and remaps their references, including strings the app pass adds
    // later (LLP 1121 stage 4).
    struct value_at_slice_pair_list values;
    // The first of each set of equal type rows; a resumed plan can hold duplicates.
    struct type_kind_u32_option_u32_u32_str_id_u32_tuple_u32_map types_by;
    // The first type row of each enum, by its members in order.
    struct str_id_list_u32_map enums_by;
    size_t types_indexed;
    // Equal `args` and `params` runs share one span (see `runs::Runs`).
    struct runs args_by;
    struct runs params_by;
    // The functions expanded in each code body that has any.
    struct u8_list_asm_expansion_list_map expansions;
};

enum value_at_kind : uint8_t {
    VALUE_AT_THEME,
    VALUE_AT_SLICE,
};
// Where a design value interned at finish goes.
struct value_at {
    enum value_at_kind kind;
    union {
        size_t theme;
        size_t slice;
    };
};

// A multiply-rotate hash for the pools' dedup tables: code bodies this builder assembled and the
// plan's own strings, so no key is adversarial and SipHash's cost buys nothing.
struct body_hasher {
    uint64_t value;
};

// One decoded bytecode instruction.
struct bytecode_instruction {
    // Its byte offset in the body.
    size_t pc;
    // The opcode.
    enum opcode op;
    // Integer operands in declared order.
    struct u64_x3 args;
    // The `f64` operand, if the opcode has one.
    double number;
};

// Malformed bytecode encountered while decoding at `pc`.
struct bytecode_decode_error {
    // Byte offset where decoding failed.
    size_t pc;
};

// The field concatenated by a complete `resource.map(page => page.items).flat()` expression.
struct page_projection {
    // Source of the page chain, indexed in the resource table.
    size_t resource;
    // List field in each page record.
    size_t field;
    // Element type of the flattened list.
    uint32_t item;
    // Byte offset to report when the projection exceeds a limit.
    size_t pc;
};

enum detail_kind : uint8_t {
    DETAIL_PLAIN,
    DETAIL_EMPTY,
    DETAIL_FAILURE,
    DETAIL_SCALAR,
    DETAIL_TYPED,
    DETAIL_BOUNDED,
    DETAIL_NESTED,
    DETAIL_LITERAL,
    DETAIL_CHOICE,
    DETAIL_CONSTANT,
    DETAIL_UPPER,
    DETAIL_SOURCE,
};
// A refinement of a scalar or record, or the payload of a list or option.
struct detail {
    enum detail_kind kind;
    union {
        // A primitive payload.
        enum type_kind scalar;
        // A declared record, string enum or nested payload.
        uint32_t typed;
        // A declared list with a maximum length.
        uint32_t bounded;
        // The index of a computed payload in the current `StackTypes`.
        size_t nested;
        // A string literal.
        struct str_id literal;
        // The index of the two domains in the current `StackTypes`.
        size_t choice;
        // A nonnegative integer literal that fits in a `u32`.
        uint32_t constant;
        // An upper bound on a count, such as the length of a bounded list.
        uint32_t upper;
        // Byte offset of a string producer in a traced body.
        size_t source;
    };
};

struct payload_list {
    struct payload *at;
    uint32_t count, room;
};

struct detail_detail_pair_list {
    struct detail_detail_pair *at;
    uint32_t count, room;
};

// A callback or a match can produce nested types absent from the plan's type table. These use the
// VM's value depth limit. The guard limit only bounds the operands saved across a scalar branch.
struct stack_types {
    struct payload_list nested;
    struct detail_detail_pair_list choices;
};

struct type_kind_detail_pair {
    enum type_kind first;
    struct detail second;
};

struct payload {
    struct type_kind_detail_pair element;
    struct u32_option maximum;
    struct u32_option flattened;
};

enum prefix_kind : uint8_t {
    PREFIX_PRESENT,
    PREFIX_LOCAL,
    PREFIX_COPIES,
    PREFIX_KEYS,
    PREFIX_DIRECTION,
};
struct prefix {
    enum prefix_kind kind;
    union {
        uint64_t local;
    };
};

struct type_kind_detail_pair_list {
    struct type_kind_detail_pair *at;
    uint32_t count, room;
};

struct locals {
    uint64_t booleans;
    struct type_kind_detail_pair_list typed;
};

struct stack_branch {
    struct size_size_pair target;
    struct type_kind_detail_pair_list stack;
    struct locals locals;
};

struct stack_callback {
    size_t end;
    struct type_kind_detail_pair_list stack;
    size_t locals;
    struct detail input;
    bool filter;
    bool keys;
};

enum stack_input_kind : uint8_t {
    STACK_INPUT_DECLARED,
    STACK_INPUT_KNOWN,
    STACK_INPUT_PENDING,
};
// A value supplied by the expression's evaluation frame.
struct stack_input {
    enum stack_input_kind kind;
    union {
        // Validate a typed read against the expression's result and next operation.
        uint32_t declared;
        // The resolver has already checked this operand.
        struct type_kind_detail_pair known;
    };
};

// The state before an input that needs a separate expression check. Only a suspended check
// retains its operands and branch targets.
struct resume {
    struct paused *value;
};

// Operations available when checking a typed expression.
enum expression : uint8_t {
    // A condition limited to comparisons, logic and calls allowed by the resolver.
    EXPRESSION_GUARD,
    // A guard with record projections and compatible enum and collection inputs.
    EXPRESSION_TYPED_GUARD,
    // A scalar condition that can also calculate numbers and concatenate strings.
    EXPRESSION_ARITHMETIC,
    // A computed input with typed constructors, standard library calls and callbacks.
    EXPRESSION_PRODUCER,
};

struct stack_branch_list {
    struct stack_branch *at;
    uint32_t count, room;
};

struct stack_callback_list {
    struct stack_callback *at;
    uint32_t count, room;
};

struct paused {
    enum expression mode;
    size_t pc;
    struct type_kind_detail_pair_list stack;
    struct stack_branch_list joins;
    size_t saved_values;
    struct locals locals;
    struct stack_callback_list callbacks;
};

// A cursor over a byte slice.
struct bytes_reader {
    struct u8_list bytes;
    size_t pos;
};

enum code_error_kind : uint8_t {
    CODE_ERROR_EMPTY,
    CODE_ERROR_TRUNCATED,
    CODE_ERROR_UNKNOWN_OPCODE,
    CODE_ERROR_NON_FINITE,
    CODE_ERROR_BAD_INDEX,
    CODE_ERROR_BAD_ENUM,
    CODE_ERROR_NO_RETURN,
    CODE_ERROR_BAD_JUMP,
};
// Why a code range was refused.
struct code_error {
    enum code_error_kind kind;
    union {
        struct {
            size_t pc;
        } truncated;
        struct {
            size_t pc;
            uint8_t byte;
        } unknown_opcode;
        struct {
            size_t pc;
        } non_finite;
        struct {
            size_t pc;
            struct slice table;
            uint32_t index;
        } bad_index;
        struct {
            size_t pc;
            struct slice name;
            uint8_t value;
        } bad_enum;
        // A jump that is backward or not on an instruction boundary.
        struct {
            size_t pc;
            uint32_t target;
        } bad_jump;
    };
};

enum plan_error_kind : uint8_t {
    PLAN_ERROR_TRUNCATED,
    PLAN_ERROR_BAD_MAGIC,
    PLAN_ERROR_DERIVE_ORDER,
    PLAN_ERROR_WRONG_ENTRY,
    PLAN_ERROR_WRONG_SURFACE,
    PLAN_ERROR_UNSUPPORTED_VERSION,
    PLAN_ERROR_FORMAT_DIGEST_MISMATCH,
    PLAN_ERROR_UNADMITTED_TABLE,
    PLAN_ERROR_TABLE_DIGEST_MISMATCH,
    PLAN_ERROR_BAD_COUNT,
    PLAN_ERROR_BAD_UTF8,
    PLAN_ERROR_TRAILING_BYTES,
    PLAN_ERROR_UNKNOWN_ENUM,
    PLAN_ERROR_BAD_REFERENCE,
    PLAN_ERROR_BAD_CODE,
    PLAN_ERROR_UNKNOWN_VALUE_TAG,
    PLAN_ERROR_NON_FINITE_VALUE,
    PLAN_ERROR_VALUE_TOO_DEEP,
    PLAN_ERROR_REGION_ARMS,
    PLAN_ERROR_ARM_OWNER,
    PLAN_ERROR_TIMER_WAIT,
    PLAN_ERROR_ZERO_INTERVAL,
    PLAN_ERROR_FRAME_TIMER,
    PLAN_ERROR_TIMER_DELAY,
    PLAN_ERROR_MUTATION_SLOT_OWNED,
    PLAN_ERROR_MUTATION_SLOT_TYPE,
    PLAN_ERROR_FACE_WEIGHT,
    PLAN_ERROR_FACE_STRETCH,
    PLAN_ERROR_FACE_SOURCE,
    PLAN_ERROR_DUPLICATE_FACE,
    PLAN_ERROR_STACK_MEMBERS,
    PLAN_ERROR_STACK_MEMBER,
    PLAN_ERROR_GENERIC_STACKS,
    PLAN_ERROR_TOO_MANY_STACKS,
    PLAN_ERROR_SITE_TOO_DEEP,
    PLAN_ERROR_TYPE_CYCLE,
};
// Why a plan (or a value) was refused. Nothing was adopted.
struct plan_error {
    enum plan_error_kind kind;
    union {
        struct {
            size_t needed;
            size_t available;
        } truncated;
        // An executable derive references itself or a later executable row.
        struct {
            uint32_t row;
            uint32_t dependency;
        } derive_order;
        // A plan compiled for another surface than the host's (LLP 1101.003 D9): a
        // terminal plan on a GUI host, or a GUI plan on the terminal.
        struct {
            struct slice plan;
            struct slice host;
        } wrong_surface;
        uint32_t unsupported_version;
        struct {
            uint64_t expected;
            uint64_t actual;
        } format_digest_mismatch;
        // A Format-7 plan carries a table outside the decoder's `ADMITTED` mask (`LLP
        // 1248` D4).
        struct {
            uint8_t id;
            struct slice table;
        } unadmitted_table;
        // A Format-7 `EXT_FEATURES` optional table digest differs from this decoder's
        // schema (`LLP 1248` D4).
        struct {
            struct slice table;
            uint64_t expected;
            uint64_t actual;
        } table_digest_mismatch;
        uint32_t bad_count;
        size_t trailing_bytes;
        struct {
            struct slice table;
            struct slice field;
            uint8_t value;
        } unknown_enum;
        struct {
            struct slice table;
            uint32_t row;
            struct slice field;
        } bad_reference;
        struct {
            struct slice table;
            uint32_t row;
            struct slice field;
            struct code_error error;
        } bad_code;
        uint8_t unknown_value_tag;
        // A region's arm count does not match its kind (`if`/`match` 2, `for` 1).
        struct {
            uint32_t region;
            enum region_kind kind;
            uint32_t arms;
        } region_arms;
        // An arm's back-reference names a region that does not own it.
        struct {
            uint32_t arm;
        } arm_owner;
        // A timer carries invalid wait or tolerance options (LLP 1147).
        struct {
            // The invalid timer row.
            uint32_t timer;
        } timer_wait;
        // A timer with a zero interval would never make progress.
        struct {
            uint32_t timer;
        } zero_interval;
        // A frame timer (LLP 1073) carries no interval and repeats.
        struct {
            uint32_t timer;
        } frame_timer;
        // Only a gated or keyed one-shot with a zero interval can own a delay expression.
        struct {
            uint32_t timer;
        } timer_delay;
        // A mutation needs a valid arm chain and separate status slots for repeated
        // owners.
        struct {
            uint32_t mutation;
            uint32_t slot;
        } mutation_slot_owned;
        // A mutation's result slot is not `option<T>` for the mutation's `T`.
        struct {
            uint32_t mutation;
            uint32_t slot;
        } mutation_slot_type;
        // A face's weight range leaves CSS Fonts' 1–1000 domain or runs backwards.
        struct {
            uint32_t face;
            uint16_t weight;
        } face_weight;
        // A face's stretch range is empty or runs backwards.
        struct {
            uint32_t face;
        } face_stretch;
        // A face source is not a portable local relative path.
        struct {
            uint32_t face;
        } face_source;
        // A family repeats one `(weight range, stretch range, italic)` face.
        struct {
            uint32_t family;
            uint32_t face;
            uint16_t weight;
            bool italic;
        } duplicate_face;
        // A CSS fallback stack requires one to 64 members.
        struct {
            uint32_t stack;
            uint32_t members;
        } stack_members;
        // A stack member is either a family reference or one generic, not both.
        struct {
            uint32_t member;
        } stack_member;
        // A `u16` kernel row cannot carry this many stack ids.
        size_t too_many_stacks;
        // A node or region nests deeper than `MAX_SITE_DEPTH`, or its parents form a
        // cycle; realization recurses once per level.
        struct {
            struct slice table;
            uint32_t row;
        } site_too_deep;
        // A type contains itself; every type-directed walk must end.
        struct {
            uint32_t ty;
        } type_cycle;
    };
};

struct plan_error_option {
    bool some;
    struct plan_error value;
};

// A reader that keeps its first error. Every read after it gives zero and reads nothing, so a
// decoder reads whole rows with no branch per field, then `Sticky::finish` returns the error the
// first failing read (or `Sticky::fail`) would have returned at once.
struct sticky {
    struct bytes_reader r;
    struct plan_error_option error;
};

enum code_pool_storage_kind : uint8_t {
    CODE_POOL_STORAGE_FLAT,
    CODE_POOL_STORAGE_PAGED,
};
struct code_pool_storage {
    enum code_pool_storage_kind kind;
    union {
        struct u8_list flat;
        struct pages *paged;
    };
};

// Bytecode storage. A write to a clone leaves the original mapping or pages intact.
struct code_pool {
    struct code_pool_storage value;
};

enum code_reader_kind : uint8_t {
    CODE_READER_FLAT,
    CODE_READER_PAGED,
};
// Validation reads directly from the input or reuses one private page. Scanning a running plan
// must leave the dispatch cache and its eviction order intact.
struct code_reader {
    enum code_reader_kind kind;
    union {
        struct u8_list flat;
        struct {
            struct pages *pages;
            struct size_u8_list_pair_option held;
        } paged;
    };
};

enum slice_inner_kind : uint8_t {
    SLICE_INNER_BORROWED,
    SLICE_INNER_PAGE,
    SLICE_INNER_SHORT,
    SLICE_INNER_OWNED,
};
struct slice_inner {
    enum slice_inner_kind kind;
    union {
        struct u8_list borrowed;
        struct {
            struct u8_list page;
            size_t start;
            size_t end;
        } page;
        struct {
            uint8_t len;
            struct u8_x11 bytes;
        } short_;
        struct u8_list owned;
    };
};

// A read-only view of one bytecode body from a `crate::Plan`.
//
// For borrowed or small owned pools this holds a zero-cost slice reference. For paged compressed
// pools a single-page body holds a reference-counted cached page without copying, or a copy of
// its few bytes when it was kept apart from the page. A rare multi-page span owns its assembled
// bytes.
struct code_slice {
    struct slice_inner inner;
};

// A body of at most `SHORT_BODY` bytes, or a free slot when `len` is 0.
struct short_ {
    uint32_t offset;
    uint8_t len;
    struct u8_x11 bytes;
};

struct short__list {
    struct short_ *at;
    uint32_t count, room;
};

// Short bodies by offset, in a table with linear probing. A turn reads the literals of each node
// it renders, and the compiler stores a literal once, where the app first uses it. One screen can
// therefore read a few bytes from more pages than the page cache holds.
struct short_bodies {
    struct short__list table;
    size_t used;
    // The most slots the table may have: a power of two, or 0 to keep no bodies.
    size_t limit;
};

struct page_cache {
    struct u32_x16 pages;
    struct u64_x16 ticks;
    struct u8_list_option_x16 slots;
    uint64_t clock;
    size_t live_bytes;
    size_t occupied;
    size_t capacity;
    // Whether the pages in use have outnumbered the slots, so that short bodies are kept.
    bool evicted;
    struct short_bodies short_;
};

struct paged_code;
struct pages {
    void *self;
    struct paged_code *(*data)(void *);
    void (*write_all)(void *, struct u8_list *);
    struct u8_list (*to_vec)(void *);
    bool (*eq_slice)(void *, struct u8_list);
    bool (*eq_paged)(void *, struct paged_code *);
    struct u8_list_option (*get)(void *, size_t, size_t);
    struct u8_list_option (*validate_range)(void *, size_t, size_t, struct size_u8_list_pair_option *);
    struct u8_list (*materialize)(void *);
};

struct paged_code {
    size_t len;
    struct u32_list offsets;
    struct u8_list payload;
    struct page_cache cache;
    struct u8_list_option materialized;
};

struct origin_order {
    uint32_t field;
    bool descending;
};

// A collection write and the expression that supplies its argument.
struct write_site {
    // Action containing the site.
    uint32_t action;
    // Byte offset of the marker from the start of the action body.
    uint32_t statement_offset;
    // Operation issued at the site.
    enum collection_operation operation;
    // Whole, independently assembled argument expression in the code pool.
    struct plan_code argument;
    // Arm-independent `option<Failure>` slot shared by placements of the authored write.
    struct u32_option result;
    // Dedicated pending boolean, paired with `result` on a named write.
    struct u32_option pending;
};

// What a served declaration adds: source, optional second key, and optional field pointers.
struct served_part {
    // The source's `fetches` row, asked with no arguments.
    uint32_t source;
    // Optional second key field for a two-field composite key.
    struct u32_option second_key;
    // Per-field RFC 6901 JSON Pointers in shape order (`""` = declared name); empty if
    // unused.
    struct slice_list field_pointers;
};

struct write_site_list {
    struct write_site *at;
    uint32_t count, room;
#if PLAN_ACCOUNT_WORK
    struct write_site_work *work;
#endif
};

#include "collection/write-sites.h"

struct served_part_option {
    bool some;
    struct served_part value;
};

// A collection and its one list region.
struct collection_declaration {
    // Collection name used in refusals.
    struct slice name;
    // Record type of a row.
    uint32_t shape;
    // Key field of that record.
    uint32_t key;
    // Authority ordinal: `ORIGIN` or `SERVED`.
    uint8_t authority;
    // The order payload. `KEY_ASCENDING` uses the original one-byte form.
    struct u8_list order;
    // Repeated region under the collection list node.
    uint32_t region;
    // Estimated row height.
    double pitch;
    // Opening status, initialized true.
    uint32_t pending;
    // Usable window for current demand, initialized false.
    uint32_t current;
    // Collection failure, initialized to `none`.
    uint32_t failure;
    // Write placements in compiler order.
    struct write_site_list sites;
    // For each field of the row shape, in order, the entity an `Id` field names, else empty:
    // the plan's types carry an id by its carrier alone.
    struct slice_list entities;
    // The source a `SERVED` declaration's rows come from; none for any other. Written after
    // the declaration's fields, under `SERVED_DIGEST`, only when served, so an origin
    // envelope keeps its bytes.
    struct served_part_option served;
};

// The purpose for which the caller reads an envelope.
enum collection_admission : uint8_t {
    // Open the plan with a collection port.
    COLLECTION_ADMISSION_OPEN,
    // The target has no collection port.
    COLLECTION_ADMISSION_NO_PORT,
    // Attempt an in-place structural edit, update validation or rollback.
    COLLECTION_ADMISSION_IN_PLACE,
};

enum collection_refusal_kind : uint8_t {
    COLLECTION_REFUSAL_COUNT,
    COLLECTION_REFUSAL_NAME,
    COLLECTION_REFUSAL_AUTHORITY,
    COLLECTION_REFUSAL_ORDER,
    COLLECTION_REFUSAL_PITCH,
    COLLECTION_REFUSAL_SHAPE,
    COLLECTION_REFUSAL_KEY,
    COLLECTION_REFUSAL_REGION,
    COLLECTION_REFUSAL_ACTION,
    COLLECTION_REFUSAL_STATEMENT,
    COLLECTION_REFUSAL_ARGUMENT,
    COLLECTION_REFUSAL_RESULT_SLOT,
    COLLECTION_REFUSAL_STATUS_SLOT,
    COLLECTION_REFUSAL_BODY_GUARD,
    COLLECTION_REFUSAL_TOO_LARGE,
    COLLECTION_REFUSAL_NO_PORT,
    COLLECTION_REFUSAL_REPLACE_WHOLE,
    COLLECTION_REFUSAL_SET_FIELDS,
    COLLECTION_REFUSAL_ACCOUNT_POLICY,
    COLLECTION_REFUSAL_ACCOUNT_SOURCE,
    COLLECTION_REFUSAL_ACCOUNT_PROJECTION,
    COLLECTION_REFUSAL_ACCOUNT_FETCH,
    COLLECTION_REFUSAL_DECLARATION,
    COLLECTION_REFUSAL_SOURCE,
};
// Why a collection declaration was refused.
struct collection_refusal {
    enum collection_refusal_kind kind;
    union {
        struct slice account_fetch;
        struct plan_error declaration;
    };
};

enum collection_error_kind : uint8_t {
    COLLECTION_ERROR_FORMAT,
    COLLECTION_ERROR_COLLECTION,
    COLLECTION_ERROR_PRODUCT_LINKS,
};
// A malformed wire record or a refusal that identifies the collection.
struct collection_error {
    enum collection_error_kind kind;
    union {
        // Bad framing or invalid v6 body.
        struct plan_error format;
        // Refusal for a named collection.
        struct {
            // The declared name.
            struct slice name;
            // The invalid field or unavailable operation.
            struct collection_refusal reason;
        } collection;
        // The product did not select the reader for this collection's declaration.
        struct {
            // The name read before the refusal.
            struct slice name;
        } product_links;
    };
};

// The sole-copy policy carried by an account origin envelope.
struct account_partition {
    uint8_t policy;
};

struct account_partition_option {
    bool some;
    struct account_partition value;
};

// A plan's answer to `Plan::needs_account_classification`, computed when first asked and kept: 0
// not yet asked, 1 no, 2 yes.
struct classification {
    uint8_t answer;
};

// A validated collection declaration and its inner plan.
struct collection_plan {
    struct plan plan;
    struct collection_declaration declaration;
    struct account_partition_option account;
    struct u32_bool_pair_option projected;
    // The next-page settings of a paged envelope, which only its reader sets.
    struct paging *paging;
    // Whether the inner plan's resources need account classification, once asked
    // (`CollectionPlan::needs_account_classification`).
    struct classification classification;
#if PLAN_ACCOUNT_WORK
    struct account_frame_work account_work;
#endif
};

// Inspect only the Format-7 sparse rows needed to resolve declaration references and locate
// `REGIONS` for guard rewriting (`LLP 1248` D4). The ordinary decoder still reads and validates
// the entire normalized body under `BODY_TABLES`.
struct body_body {
    struct u8_list_x79 tables;
    struct u32_x3 header_slots;
    struct u8_list code;
    size_t regions_at;
};

// The next-page settings carried only in a paged envelope.
struct paging {
    uint8_t next_kind;
    struct slice cursor_pointer;
    struct slice query_param;
    // The maximum replies admitted by the page loop.
    uint16_t max_pages;
};

enum region_map_kind : uint8_t {
    REGION_MAP_DENSE,
    REGION_MAP_SPARSE,
};
struct region_map {
    enum region_map_kind kind;
    union {
        struct u32_list dense;
        struct u32_u32_pair_list sparse;
    };
};

enum arm_key_kind : uint8_t {
    ARM_KEY_NUMBER,
    ARM_KEY_CATEGORY,
    ARM_KEY_TEXT,
    ARM_KEY_ANY,
};
// What the value of one arm in a `.match` message is.
struct arm_key {
    enum arm_key_kind kind;
    union {
        // This whole number.
        int64_t number;
        // A number of this category in the table's language, one of `PLURAL_CATEGORIES`.
        struct slice category;
        // A value that prints as this text.
        struct slice text;
    };
};

struct arm_key_slice_pair_list {
    struct arm_key_slice_pair *at;
    uint32_t count, room;
};

enum i18n_message_kind : uint8_t {
    I18N_MESSAGE_SIMPLE,
    I18N_MESSAGE_MATCH,
};
// A catalog entry (`LLP 1060` §3).
struct i18n_message {
    enum i18n_message_kind kind;
    union {
        // One text.
        struct slice simple;
        // One text of several.
        struct {
            // The argument that chooses, without `$`.
            struct slice selector;
            // `.input {$selector :number}`: the arms are numbers and plural
            // categories.
            bool number;
            // Each arm's key and its validated text, in source order.
            struct arm_key_slice_pair_list arms;
        } match;
    };
};

enum lending_kind : uint8_t {
    LENDING_ALL,
    LENDING_POOLS,
};
struct lending {
    enum lending_kind kind;
    union {
        struct u8_list all;
        struct u8_list pools;
    };
};

// A decoded plan keeps its validation mask only while the plan is immutable. Extracting a bare
// PlanRef loses the proof, even if the caller shares it again.
struct plan_input {
    struct plan *plan;
    struct u128_option digest;
};

// An admission pass can reuse validation only for the same immutable plan and table mask. Page
// selection also changes instruction operand checks.
struct plan_view {
    const struct plan *plan;
    struct u128_option digest;
};

// The Format 7 table groups a product can decode. The wire reader and the validation pass must
// select the same groups for a given plan.
struct tables {
    // Component and frame records for typed routes or compiled components.
    bool components;
    // Resource pagination metadata, independent of code pool paging.
    bool paginated;
    // Shared arithmetic functions.
    bool functions;
    // Private failure actions for mutations.
    bool failures;
    // Fallback JSON members for failed HTTP requests.
    bool refusals;
    // Sources whose answers are kept up to date.
    bool lives;
    // Limits on one request.
    bool timeouts;
    // Expressions read when gated or keyed tasks arm.
    bool timer_delays;
    // Declared scalar literals for omitted fields.
    bool field_defaults;
};

struct plan_value_list {
    struct plan_value *at;
    uint32_t count, room;
};

enum plan_value_kind : uint8_t {
    PLAN_VALUE_NUMBER,
    PLAN_VALUE_BOOL,
    PLAN_VALUE_STR,
    PLAN_VALUE_UNIT,
    PLAN_VALUE_OPTION,
    PLAN_VALUE_LIST,
    PLAN_VALUE_RECORD,
};
// A runtime value.
//
// Text is two variants, one meaning: `Value::InlineStr` holds up to `InlineStr::CAP` bytes in the
// value itself and `Value::HeapStr` the rest, shared by count. Construction picks (`Value::str`,
// `From`); both payloads are opaque, so text is read through `Value::as_str` and nothing outside
// this crate matches either variant for its text. A wildcard arm that meant "not text" must name
// both, or ask `is_str` (LLP 1017.003 §"The value's text").
struct plan_value {
    enum plan_value_kind kind;
    union {
        // IEEE 754 binary64.
        double number;
        // A boolean.
        bool bool_;
        // UTF-8 text longer than `InlineStr::CAP` bytes.
        struct slice str;
        // `none` or `some(v)`.
        struct plan_value *option;
        // An ordered list.
        struct plan_value_list list;
        // A record; fields by position per its type.
        struct plan_value_list record;
    };
};

struct slice_launch_set_launch_pair_list {
    struct slice_launch_set_launch_pair *at;
    uint32_t count, room;
};

enum launch_set_launch_kind : uint8_t {
    LAUNCH_SET_LAUNCH_LITERAL,
    LAUNCH_SET_LAUNCH_ROUTE_NAME,
    LAUNCH_SET_LAUNCH_PARAM,
    LAUNCH_SET_LAUNCH_QUERY,
    LAUNCH_SET_LAUNCH_EQ,
    LAUNCH_SET_LAUNCH_NOT,
    LAUNCH_SET_LAUNCH_IF,
    LAUNCH_SET_LAUNCH_RECORD,
    LAUNCH_SET_LAUNCH_OPT_SOME,
};
// What a launch URL decides: a literal, the top route entry's name, one of its path or query
// parameters, or a test over those.
struct launch_set_launch {
    enum launch_set_launch_kind kind;
    union {
        // A literal.
        struct plan_value literal;
        // The top entry's path parameter at this place of the route table's parameter
        // record (`exact_route::Table::param_names`); unbound, it is empty.
        uint16_t param;
        // The top entry's query parameter of this name, as `searchParam` reads it.
        struct slice query;
        // Whether the two are equal.
        struct {
            struct launch_set_launch *left;
            struct launch_set_launch *right;
        } eq;
        // The negation of a boolean.
        struct launch_set_launch *not;
        // The second when the first holds, else the third.
        struct {
            struct launch_set_launch *condition;
            struct launch_set_launch *yes;
            struct launch_set_launch *no;
        } if_;
        // A record constructor whose field names were resolved from the plan's type table
        // (`LLP 1240.002` D2).
        struct slice_launch_set_launch_pair_list record;
        // An optional value (`Some(v)`).
        struct launch_set_launch *opt_some;
    };
};

enum launch_body_slice_kind : uint8_t {
    LAUNCH_BODY_SLICE_EMPTY,
    LAUNCH_BODY_SLICE_JSON,
    LAUNCH_BODY_SLICE_GRAPHQL,
};
// How a launch row's HTTP request body is encoded (`LLP 1240.002` D2).
struct launch_body_slice {
    enum launch_body_slice_kind kind;
    union {
        // GraphQL envelope `{"query": document, "variables": { ... }}` (`body graphql`).
        struct slice graphql;
    };
};

// One request `Open` makes at every launch URL whose top route entry opens `gate`.
struct launch_row_slice {
    // The resource that asks it, which is the issued request's target.
    struct slice resource;
    // The declared source.
    struct slice source;
    // `GET`, or verified read-only GraphQL `POST` (`LLP 1240.002` D2).
    struct slice method;
    // The RFC 6570 level-1 template over the parameters `args` names.
    struct slice url;
    // The literal origin, which is the request's grant.
    struct slice origin;
    // The headers it sends, none templated, `Accept` (and `Content-Type` for JSON bodies)
    // included.
    struct slice_slice_pair_list headers;
    // How the request body is encoded (`Empty` for `GET`, `Json` or `Graphql` for read-only
    // `POST`).
    struct launch_body_slice body;
    // A boolean over the launch URL; true for a resource with no `when`.
    struct launch_set_launch gate;
    // Each source parameter's name and its argument: a literal, the route name, a path or
    // query parameter, a record of those, or a branch on the URL between two of one kind.
    struct slice_launch_set_launch_pair_list args;
};

struct launch_row_slice_list {
    struct launch_row_slice *at;
    uint32_t count, room;
};

struct slice_slice_launch_set_launch_option_triple_list {
    struct slice_slice_launch_set_launch_option_triple *at;
    uint32_t count, room;
};

// A plan's launch set: at most `LAUNCH_ROWS` rows, and each resource that derives none with why.
struct launch_set_slice {
    // The rows.
    struct launch_row_slice_list rows;
    // Each resource that derives no row, why, and its gate when the gate was decided and
    // something else refused, so a host can answer whether a route reads it at start.
    struct slice_slice_launch_set_launch_option_triple_list refused;
    // The cost law's count: resources visited, instructions read, term nodes built, declared
    // sources' names, headers and Forma tokens' names read, rows built, and bytes of text
    // charged, the term nodes' and the headers a row copies. Each saturates; none is compared
    // with a bound.
    struct u32_x8 visits;
};

// The plan as the derivation reads it. Each declared source's name, each header and each Forma
// token's name is read here and counted as it is read, so a scan added to the derivation is
// counted.
struct launch_set_reads {
    // The plan.
    const struct plan *plan;
    struct u8_list code;
    struct u32_x8 visits;
    // The instructions, term nodes and bytes of text the resource being read has spent.
    struct u32_x3 spent;
};

struct str_id_list {
    struct str_id *at;
    uint32_t count, room;
};

// Each declared source by name and each Forma token's name, each read once.
struct launch_set_index {
    struct fetches_row_list fetches;
    struct slice_size_pair_list sources;
    struct str_id_list tokens;
};

enum abs_kind : uint8_t {
    ABS_ROUTER,
    ABS_ENTRY,
    ABS_PARAMS,
    ABS_TERM,
};
// A value while a gate or an argument is read. The top entry's fields are at the places the
// runner checks its router against (`id, name, url, tab, params, fragment`).
struct abs {
    enum abs_kind kind;
    union {
        struct launch_set_launch term;
    };
};

struct abs_list {
    struct abs *at;
    uint32_t count, room;
};

struct abs_bool_pair_list {
    struct abs_bool_pair *at;
    uint32_t count, room;
};

struct scratch {
    struct abs_list stack;
    struct abs_bool_pair_list locals;
};

struct jump_checks {
    struct u64_list boundaries;
    struct size_u32_pair_list jumps;
    struct size_size_pair_list bodies;
    struct u64_x512 validated;
};

// What the host last said. The default is the bake's answer: a visible, online page with focus
// and no share sheet.
struct page_page {
    // `document.visibilityState == "hidden"`: nothing of the page can be seen. A window
    // behind another is still visible.
    bool hidden;
    // Whether the app runs in the background, where the host says so apart from `hidden` (LLP
    // 1133.025 D11 item 7): a desktop host tells `false` for a window that is not showing
    // while the person is at the machine (a menu-bar app, a window closed to the Dock), and
    // `true` only for a wake or a headless session. `None` where the host does not tell them
    // apart (iOS, Android, the web), which reads `hidden`.
    struct bool_option background;
    // `navigator.onLine`: says as little as the web's; `true` promises no origin can be
    // reached.
    bool on_line;
    // `typeof navigator.share === "function"` (LLP 1069.003 D5).
    bool can_share;
    // `share(files=[…])` takes `app:/` files: Apple's sheets, and a browser whose
    // `navigator.canShare({files})` is true (LLP 1125 D12).
    bool can_share_files;
    // `share(files=["#id"])` takes an element's picture: iOS and macOS, never the web (LLP
    // 1125 D12).
    bool can_share_pictures;
    // `typeof showOpenFilePicker === "function"`: `showOpenFilePicker` and
    // `showDirectoryPicker` open a document in place, where without them they refuse with
    // `cancel` (LLP 1069.010 D2; a Mac and an iPhone have them, Linux, Firefox and Safari do
    // not). Save always works: a browser without its picker downloads.
    bool can_open_files;
    // An `iframe`'s `partition` is honoured: its guest is a top-level page with that
    // partition's storage, so the app chooses its fallback before a frame mounts (Apple;
    // never the web, LLP 1020.002 D1).
    bool iframe_partition;
    // `document.hasFocus()`: the page's window is the one the system's keyboard focus is in
    // (window `focus` and `blur` move it). A visible window behind another's has no focus; a
    // hidden page never has it.
    bool has_focus;
    // How the browser loaded the page, for its whole life, as an index into
    // `NAVIGATION_TYPES` (0 where no browser loaded it).
    uint8_t navigation;
    // The host has backgrounded the app and will stop its ordinary work, until execution
    // resumes. Gated resources and sequences stop in the transition commit (LLP 1069.000 D2;
    // LLP 1125 D4).
    bool frozen;
    // The page is put away, kept whole, as the back/forward cache keeps one: from its
    // `pagehide` with `persisted` true until its `pageshow`. A Mac window hidden by its close
    // (LLP 1069.010 D8); a minimized or covered one is only hidden.
    bool persisted;
    // How many times this launch the page came back from being put away: its `pageshow`
    // events with `persisted` true. Counted modulo 2^16.
    uint16_t restores;
    // The device's GPU tier as an index into `GPU_TIERS`: chosen once, before the GPU device
    // is made, from the adapter's facts or the screen's class; `high` (0) under the agent
    // until `prefer gpu-tier` . Read as `exactViewport().gpuTier`.
    uint8_t gpu_tier;
};

struct static_pool {
    // Wire records `[len: u32 LE][utf8]` borrowed directly from the plan bytes.
    struct u8_list raw;
    // Exclusive byte end in `raw` of each record (`[len: u32 LE][utf8]`).
    struct u32_list ends;
    // Pre-validated zero-copy `&'static str` spans covering every string in `raw`.
    struct slice_list spans;
    // Start byte offset in `raw` of each span in `spans`.
    struct u32_list span_starts;
    // Last span index with `span_starts[i] <= page_start` for each 8 KiB page of `raw`.
    struct u32_list page_spans;
};

enum pool_pool_kind : uint8_t {
    POOL_POOL_EMPTY,
    POOL_POOL_TEXT,
    POOL_POOL_STATIC,
};
struct pool_pool {
    enum pool_pool_kind kind;
    union {
        // Validated flat UTF-8 text without wire lengths.
        struct {
            struct slice text;
            struct u32_list ends;
        } text;
        // Pre-validated zero-copy spans sliced directly from static or mapped wire bytes.
        struct static_pool *static_;
    };
};

// A plan's strings by id: the pool its bytes decoded to, then those interned since.
struct pool_strings {
    struct pool_pool pool;
    // Strings interned after the decode; their ids follow the pool's.
    struct slice_list extra;
};

// Shared UTF-8 text: one thin pointer, cloned by count.
struct str {
    struct slice value;
};

// Text longer than `InlineStr::CAP` bytes inside a `Value`: opaque outside this crate, so text is
// read only through `Value::as_str` (LLP 1017.003 §"The value's text").
struct heap_str {
    struct slice value;
};

// Text of up to `InlineStr::CAP` bytes held inside a `Value`, no allocation: the length and the
// bytes. Opaque outside this crate, as `HeapStr` is. Safe code: the bytes are UTF-8 by
// construction, and reading them checks it.
struct inline_str {
    uint8_t len;
    struct u8_x14 bytes;
};

// A list's or a record's items, shared: one thin pointer, cloned by count.
struct shared_items {
    /* external triomphe::thin_arc::ThinArc */ void *value;
};

enum strings_piece_kind : uint8_t {
    STRINGS_PIECE_TEXT,
    STRINGS_PIECE_NAME,
};
struct strings_piece {
    enum strings_piece_kind kind;
    union {
        struct slice text;
        struct {
            struct slice name;
            struct slice raw;
        } name;
    };
};

// Identical short strings in one decoded value share one allocation (text of `InlineStr::CAP`
// bytes or less has none; this is the rest): a baked list repeats its authors, file names, style
// names and small numbers as text, and a separate allocation for each copy is most of a string's
// cost. Sharing is sound where identity is compared (`compare::same`): equal strings are equal
// values. The table is direct-mapped and bounded; a collision only keeps the later string. A
// small value never makes one.
struct value_strings {
    struct slice_option_list slots;
    uint32_t seen;
};

struct u64_plan_value_list_pair_option_list {
    struct u64_plan_value_list_pair_option *at;
    uint32_t count, room;
};

struct plan_value_list_option {
    bool some;
    struct plan_value_list value;
};

// Equal records and short lists in one decoded value share one allocation, as equal short strings
// do: a baked list repeats small objects (a reaction, a plain styled run, an empty list), and
// each copy's allocation is most of what it costs. Sound for the same reason: equal values are
// indistinguishable, so `compare::same` may hold of them. The key is shallow: scalars by content,
// a string or a nested object by its allocation, so strings and children shared first let their
// parents match; an object holding a part that is never shared is not looked up (`Pool::unique`).
// Direct-mapped and bounded; a collision keeps the later object. A small value never makes a
// table.
struct objects {
    struct u64_plan_value_list_pair_option_list slots;
    struct plan_value_list_option empty_list;
    struct plan_value_list_option empty_record;
    uint32_t seen;
};

struct plan_value_shared_list {
    struct plan_value **at;
    uint32_t count, room;
};

// Present options share a wrapper when their payloads match by shallow identity. A collision
// evicts the previous wrapper for that slot.
struct options {
    struct plan_value_shared_list slots;
    uint32_t seen;
};

// One decode shares short strings, small objects and present options.
struct value_pool {
    struct value_strings strings;
    struct objects objects;
    struct options options;
    // The items of the objects being decoded, innermost last.
    struct plan_value_list stack;
    // Skip enclosing objects when a child owns unshared storage or is a present option. Only
    // the innermost option can share its wrapper.
    bool unique;
};

struct plan_value_option {
    bool some;
    struct plan_value value;
};

struct size_plan_value_map {
    struct size_plan_value_map_entry *at;
    uint32_t count, room;
};

struct u32_option_plan_code_bool_triple_list_list {
    struct u32_option_plan_code_bool_triple_list *at;
    uint32_t count, room;
};

struct u32_option_plan_code_bool_triple_list {
    struct u32_option_plan_code_bool_triple *at;
    uint32_t count, room;
};

struct u32_option_plan_code_bool_triple {
    struct u32_option first;
    struct plan_code second;
    bool third;
};

struct u32_u32_plan_value_list_triple {
    uint32_t first;
    uint32_t second;
    struct plan_value_list third;
};

struct u32_u32_plan_value_list_triple_option {
    bool some;
    struct u32_u32_plan_value_list_triple value;
};

struct str_id_option {
    bool some;
    struct str_id value;
};

struct u32_u16_pair_bindings_row_map {
    struct u32_u16_pair_bindings_row_map_entry *at;
    uint32_t count, room;
};

struct page_page_option {
    bool some;
    struct page_page value;
};

struct size_plan_value_map_option {
    bool some;
    struct size_plan_value_map value;
};

struct u32_plan_value_pair_list {
    struct u32_plan_value_pair *at;
    uint32_t count, room;
};

struct u32_plan_value_pair {
    uint32_t first;
    struct plan_value second;
};

struct u32_plan_value_pair_option {
    bool some;
    struct u32_plan_value_pair value;
};

struct size_plan_value_pair_list {
    struct size_plan_value_pair *at;
    uint32_t count, room;
};

struct size_plan_value_pair {
    size_t first;
    struct plan_value second;
};

struct slice_u32_plan_value_map_map {
    struct slice_u32_plan_value_map_map_entry *at;
    uint32_t count, room;
};

struct u32_plan_value_map {
    struct u32_plan_value_map_entry *at;
    uint32_t count, room;
};

struct slice_plan_value_list_pair_list {
    struct slice_plan_value_list_pair *at;
    uint32_t count, room;
};

struct slice_plan_value_list_pair {
    struct slice first;
    struct plan_value_list second;
};

struct u32_u64_plan_value_list_pair_map {
    struct u32_u64_plan_value_list_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_plan_value_list_pair {
    uint64_t first;
    struct plan_value_list second;
};

struct size_plan_value_pair_option {
    bool some;
    struct size_plan_value_pair value;
};

struct size_plan_value_pair_option_x2 {
    struct size_plan_value_pair_option at[2];
};

struct component_uses_row_ref_bool_pair_list {
    struct component_uses_row_ref_bool_pair *at;
    uint32_t count, room;
};

struct component_uses_row_ref_bool_pair {
    const struct component_uses_row *first;
    bool second;
};

struct component_uses_row_ref_list {
    const struct component_uses_row **at;
    uint32_t count, room;
};

struct u32_component_slots_row_ref_list_map {
    struct u32_component_slots_row_ref_list_map_entry *at;
    uint32_t count, room;
};

struct component_slots_row_ref_list {
    const struct component_slots_row **at;
    uint32_t count, room;
};

struct u32_u32_pair_component_uses_row_ref_list_map {
    struct u32_u32_pair_component_uses_row_ref_list_map_entry *at;
    uint32_t count, room;
};

struct u64_plan_value_pair_list {
    struct u64_plan_value_pair *at;
    uint32_t count, room;
};

struct u64_plan_value_pair {
    uint64_t first;
    struct plan_value second;
};

struct plan_code_list {
    struct plan_code *at;
    uint32_t count, room;
};

struct slice_option_syntax_span_syntax_span_pair_plan_code_triple_list {
    struct slice_option_syntax_span_syntax_span_pair_plan_code_triple *at;
    uint32_t count, room;
};

struct slice_option_syntax_span_syntax_span_pair_plan_code_triple {
    struct slice_option first;
    struct syntax_span_syntax_span_pair second;
    struct plan_code third;
};

struct plan_option {
    bool some;
    struct plan value;
};

struct opcode_u16_type_kind_triple {
    enum opcode first;
    uint16_t second;
    enum type_kind third;
};

struct type_kind_option {
    bool some;
    enum type_kind value;
};

struct type_kind_u32_option_u32_u32_str_id_u32_tuple {
    enum type_kind first;
    struct u32_option second;
    uint32_t third;
    uint32_t fourth;
    struct str_id fifth;
    uint32_t sixth;
};

struct detail_option {
    bool some;
    struct detail value;
};

struct bytecode_instruction_bytecode_decode_error_result_list {
    struct bytecode_instruction_bytecode_decode_error_result *at;
    uint32_t count, room;
};

struct bytecode_instruction_bytecode_decode_error_result {
    bool ok;
    union {
        struct bytecode_instruction value;
        struct bytecode_decode_error error;
    };
};

struct page_projection_option {
    bool some;
    struct page_projection value;
};

struct arm_key_slice_pair {
    struct arm_key first;
    struct slice second;
};

struct strings_piece_slice_result_list {
    struct strings_piece_slice_result *at;
    uint32_t count, room;
};

struct strings_piece_slice_result {
    bool ok;
    union {
        struct strings_piece value;
        struct slice error;
    };
};

struct opcode_u32_option_pair {
    enum opcode first;
    struct u32_option second;
};

struct opcode_u32_option_pair_option {
    bool some;
    struct opcode_u32_option_pair value;
};

struct type_kind_bool_pair {
    enum type_kind first;
    bool second;
};

struct type_kind_bool_pair_option {
    bool some;
    struct type_kind_bool_pair value;
};

struct launch_set_launch_slice_result {
    bool ok;
    union {
        struct launch_set_launch value;
        struct slice error;
    };
};

struct slice_launch_set_launch_pair {
    struct slice first;
    struct launch_set_launch second;
};

struct abs_bool_pair {
    struct abs first;
    bool second;
};

struct launch_set_reads_mut_launch_set_index_mut_pair {
    struct launch_set_reads *first;
    struct launch_set_index *second;
};

struct launch_set_launch_list {
    struct launch_set_launch *at;
    uint32_t count, room;
};

struct launch_set_launch_launch_set_launch_list_pair {
    struct launch_set_launch first;
    struct launch_set_launch_list second;
};

struct abs_ref_list {
    const struct abs **at;
    uint32_t count, room;
};

struct region_kind_x3 {
    enum region_kind at[3];
};

struct region_kind_option {
    bool some;
    enum region_kind value;
};

struct handlers_row_ref_list {
    const struct handlers_row **at;
    uint32_t count, room;
};

struct surface_args_mode_x2 {
    enum surface_args_mode at[2];
};

struct surface_args_mode_option {
    bool some;
    enum surface_args_mode value;
};

struct render_policy_x4 {
    enum render_policy at[4];
};

struct render_policy_option {
    bool some;
    enum render_policy value;
};

struct u64_plan_value_list_pair_option {
    bool some;
    struct u64_plan_value_list_pair value;
};

struct event_kind_x98 {
    enum event_kind at[98];
};

struct event_kind_option {
    bool some;
    enum event_kind value;
};

struct type_kind_x7 {
    enum type_kind at[7];
};

struct activate_policy_x4 {
    enum activate_policy at[4];
};

struct activate_policy_option {
    bool some;
    enum activate_policy value;
};

struct expression_option {
    bool some;
    enum expression value;
};

struct value_at_slice_pair {
    struct value_at first;
    struct slice second;
};

struct plan_code_option {
    bool some;
    struct plan_code value;
};

struct paint_policy_x2 {
    enum paint_policy at[2];
};

struct paint_policy_option {
    bool some;
    enum paint_policy value;
};

struct stack_member_kind_x9 {
    enum stack_member_kind at[9];
};

struct stack_member_kind_option {
    bool some;
    enum stack_member_kind value;
};

struct params_range_option {
    bool some;
    struct params_range value;
};

struct slice_args_range_pair {
    struct slice first;
    struct args_range second;
};

struct slice_args_range_pair_option {
    bool some;
    struct slice_args_range_pair value;
};

struct plan_code_plan_code_pair {
    struct plan_code first;
    struct plan_code second;
};

struct plan_code_plan_code_pair_option {
    bool some;
    struct plan_code_plan_code_pair value;
};

struct stdlib_x84 {
    enum stdlib at[84];
};

struct stdlib_option {
    bool some;
    enum stdlib value;
};

struct type_kind_detail_pair_option {
    bool some;
    struct type_kind_detail_pair value;
};

struct stdlib_default_list {
    struct stdlib_default *at;
    uint32_t count, room;
};

struct route_param_kind_x5 {
    enum route_param_kind at[5];
};

struct route_param_kind_option {
    bool some;
    enum route_param_kind value;
};

struct route_presentation_x4 {
    enum route_presentation at[4];
};

struct route_presentation_option {
    bool some;
    enum route_presentation value;
};

struct bindings_row_size_pair {
    struct bindings_row first;
    size_t second;
};

struct bindings_row_size_pair_option {
    bool some;
    struct bindings_row_size_pair value;
};

struct collection_plan_u8_list_pair {
    struct collection_plan first;
    struct u8_list second;
};

struct stack_input_option {
    bool some;
    struct stack_input value;
};

struct opcode_x66 {
    enum opcode at[66];
};

struct opcode_option {
    bool some;
    enum opcode value;
};

struct generated_operand_list {
    struct generated_operand *at;
    uint32_t count, room;
};

struct builder_face_list {
    struct builder_face *at;
    uint32_t count, room;
};

struct stack_member_kind_u32_option_pair_list {
    struct stack_member_kind_u32_option_pair *at;
    uint32_t count, room;
};

struct stack_member_kind_u32_option_pair {
    enum stack_member_kind first;
    struct u32_option second;
};

struct slice_plan_code_pair_list {
    struct slice_plan_code_pair *at;
    uint32_t count, room;
};

struct slice_plan_code_pair {
    struct slice first;
    struct plan_code second;
};

struct event_kind_u32_plan_code_list_triple_list {
    struct event_kind_u32_plan_code_list_triple *at;
    uint32_t count, room;
};

struct event_kind_u32_plan_code_list_triple {
    enum event_kind first;
    uint32_t second;
    struct plan_code_list third;
};

struct u8_bindings_row_list_pair_list {
    struct u8_bindings_row_list_pair *at;
    uint32_t count, room;
};

struct u8_bindings_row_list_pair {
    uint8_t first;
    struct bindings_row_list second;
};

struct u32_plan_code_list_pair_list {
    struct u32_plan_code_list_pair *at;
    uint32_t count, room;
};

struct u32_plan_code_list_pair {
    uint32_t first;
    struct plan_code_list second;
};

struct collection_declaration_list {
    struct collection_declaration *at;
    uint32_t count, room;
};

struct asm_arg_list {
    struct asm_arg *at;
    uint32_t count, room;
};

struct generated_mutation_mode_x3 {
    enum generated_mutation_mode at[3];
};

struct generated_mutation_mode_option {
    bool some;
    enum generated_mutation_mode value;
};

struct binding_kind_x2 {
    enum binding_kind at[2];
};

struct binding_kind_option {
    bool some;
    enum binding_kind value;
};

struct detail_detail_pair {
    struct detail first;
    struct detail second;
};

struct launch_set_launch_option {
    bool some;
    struct launch_set_launch value;
};

struct slice_slice_launch_set_launch_option_triple {
    struct slice first;
    struct slice second;
    struct launch_set_launch_option third;
};

struct collection_plan_paging_pair {
    struct collection_plan first;
    struct paging second;
};

struct bytecode_instruction_list {
    struct bytecode_instruction *at;
    uint32_t count, room;
};

struct bindings_row_option {
    bool some;
    struct bindings_row value;
};

struct paging_option {
    bool some;
    struct paging value;
};

struct bool_slice_pair_plan_code_map {
    struct bool_slice_pair_plan_code_map_entry *at;
    uint32_t count, room;
};

struct opcode_list {
    enum opcode *at;
    uint32_t count, room;
};

struct render_policy_activate_policy_paint_policy_triple {
    enum render_policy first;
    enum activate_policy second;
    enum paint_policy third;
};

struct str_id_size_map {
    struct str_id_size_map_entry *at;
    uint32_t count, room;
};

struct plan_code_x1 {
    struct plan_code at[1];
};

struct plan_code_x2 {
    struct plan_code at[2];
};

struct plan_code_x8 {
    struct plan_code at[8];
};

struct slice_plan_value_list_plan_value_ref_triple {
    struct slice first;
    struct plan_value_list second;
    const struct plan_value *third;
};

struct slice_plan_value_list_plan_value_ref_triple_option {
    bool some;
    struct slice_plan_value_list_plan_value_ref_triple value;
};

struct slice_plan_value_list_pair_option {
    bool some;
    struct slice_plan_value_list_pair value;
};

struct u32_str_id_option_pair {
    uint32_t first;
    struct str_id_option second;
};

struct u32_str_id_option_pair_option {
    bool some;
    struct u32_str_id_option_pair value;
};

struct u32_u32_str_id_option_pair_pair_option_x64_box_list {
    struct u32_u32_str_id_option_pair_pair_option_x64 **at;
    uint32_t count, room;
};

struct u32_u32_str_id_option_pair_pair {
    uint32_t first;
    struct u32_str_id_option_pair second;
};

struct u32_u32_str_id_option_pair_pair_option {
    bool some;
    struct u32_u32_str_id_option_pair_pair value;
};

struct u32_u32_str_id_option_pair_pair_option_x64 {
    struct u32_u32_str_id_option_pair_pair_option at[64];
};

struct type_kind_detail_pair_option_list {
    struct type_kind_detail_pair_option *at;
    uint32_t count, room;
};

struct u32_option_plan_code_bool_triple_list_option {
    bool some;
    struct u32_option_plan_code_bool_triple_list value;
};

struct u32_u32_str_id_option_pair_pair_option_option {
    bool some;
    struct u32_u32_str_id_option_pair_pair_option value;
};

struct slice_plan_value_ref_pair {
    struct slice first;
    const struct plan_value *second;
};

struct slice_plan_value_ref_pair_option {
    bool some;
    struct slice_plan_value_ref_pair value;
};

struct plan_value_ref_size_pair {
    const struct plan_value *first;
    size_t second;
};

struct plan_value_ref_size_pair_option {
    bool some;
    struct plan_value_ref_size_pair value;
};

struct size_u64_pair_u8_list_plan_value_pair_list_map {
    struct size_u64_pair_u8_list_plan_value_pair_list_map_entry *at;
    uint32_t count, room;
};

struct u8_list_plan_value_pair_list {
    struct u8_list_plan_value_pair *at;
    uint32_t count, room;
};

struct u8_list_plan_value_pair {
    struct u8_list first;
    struct plan_value second;
};

struct plan_value_slice_result {
    bool ok;
    union {
        struct plan_value value;
        struct slice error;
    };
};

struct plan_value_slice_result_option {
    bool some;
    struct plan_value_slice_result value;
};

struct plan_value_slice_result_option_option {
    bool some;
    struct plan_value_slice_result_option value;
};

struct plan_value_size_pair {
    struct plan_value first;
    size_t second;
};

struct plan_value_size_pair_option {
    bool some;
    struct plan_value_size_pair value;
};

struct plan_value_option_option {
    bool some;
    struct plan_value_option value;
};

struct opcode_u64_x3_pair {
    enum opcode first;
    struct u64_x3 second;
};

struct page_page_page_page_pair {
    struct page_page first;
    struct page_page second;
};

struct page_page_page_page_pair_option {
    bool some;
    struct page_page_page_page_pair value;
};

struct plan_value_list_size_pair {
    struct plan_value_list first;
    size_t second;
};

struct plan_value_list_size_pair_option {
    bool some;
    struct plan_value_list_size_pair value;
};

struct plan_value_x4 {
    struct plan_value at[4];
};

struct plan_value_ref_list {
    const struct plan_value **at;
    uint32_t count, room;
};

struct plan_value_x5 {
    struct plan_value at[5];
};

struct plan_value_x5_option {
    bool some;
    struct plan_value_x5 value;
};

struct plan_value_option_bool_pair {
    struct plan_value_option first;
    bool second;
};

struct plan_value_plan_value_pair {
    struct plan_value first;
    struct plan_value second;
};

struct plan_value_plan_value_pair_option {
    bool some;
    struct plan_value_plan_value_pair value;
};

struct component_uses_row_ref_u32_pair_list {
    struct component_uses_row_ref_u32_pair *at;
    uint32_t count, room;
};

struct component_uses_row_ref_u32_pair {
    const struct component_uses_row *first;
    uint32_t second;
};

struct opcode_u64_pair {
    enum opcode first;
    uint64_t second;
};

struct opcode_u64_pair_option {
    bool some;
    struct opcode_u64_pair value;
};

struct u32_plan_value_list_pair {
    uint32_t first;
    struct plan_value_list second;
};

struct plan_value_size_set_pair_option_list {
    struct plan_value_size_set_pair_option *at;
    uint32_t count, room;
};

struct plan_value_size_set_pair {
    struct plan_value first;
    struct size_set second;
};

struct plan_value_size_set_pair_option {
    bool some;
    struct plan_value_size_set_pair value;
};

struct plan_code_u32_option_pair_list {
    struct plan_code_u32_option_pair *at;
    uint32_t count, room;
};

struct plan_code_u32_option_pair {
    struct plan_code first;
    struct u32_option second;
};

struct slice_plan_value_option_pair {
    struct slice first;
    struct plan_value_option second;
};

struct slice_plan_value_option_pair_option {
    bool some;
    struct slice_plan_value_option_pair value;
};

struct u32_slice_u32_option_plan_value_option_tuple {
    uint32_t first;
    struct slice second;
    struct u32_option third;
    struct plan_value_option fourth;
};

struct event_kind_slice_pair {
    enum event_kind first;
    struct slice second;
};

struct event_kind_slice_pair_x5 {
    struct event_kind_slice_pair at[5];
};

struct event_kind_slice_pair_x3 {
    struct event_kind_slice_pair at[3];
};

struct u32_nodes_row_pair_list {
    struct u32_nodes_row_pair *at;
    uint32_t count, room;
};

struct u32_nodes_row_pair {
    uint32_t first;
    struct nodes_row second;
};

struct nodes_row_option {
    bool some;
    struct nodes_row value;
};

struct u32_bindings_row_pair {
    uint32_t first;
    struct bindings_row second;
};

struct u32_bindings_row_pair_option {
    bool some;
    struct u32_bindings_row_pair value;
};

struct u64_opcode_u64_triple_list {
    struct u64_opcode_u64_triple *at;
    uint32_t count, room;
};

struct u64_opcode_u64_triple {
    uint64_t first;
    enum opcode second;
    uint64_t third;
};

struct u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple {
    struct u64_opcode_u64_triple_list first;
    struct u64_opcode_u64_triple second;
    struct u64_opcode_u64_triple third;
};

struct u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple_option {
    bool some;
    struct u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple value;
};

struct plan_value_x2 {
    struct plan_value at[2];
};

struct u64_opcode_u64_triple_list_plan_value_x2_pair {
    struct u64_opcode_u64_triple_list first;
    struct plan_value_x2 second;
};

struct u64_opcode_u64_triple_list_plan_value_x2_pair_option {
    bool some;
    struct u64_opcode_u64_triple_list_plan_value_x2_pair value;
};

struct u64_opcode_u64_triple_list_u64_pair {
    struct u64_opcode_u64_triple_list first;
    uint64_t second;
};

struct u64_opcode_u64_triple_list_u64_pair_option {
    bool some;
    struct u64_opcode_u64_triple_list_u64_pair value;
};

struct plan_value_x2_option {
    bool some;
    struct plan_value_x2 value;
};

struct plan_value_option_list {
    struct plan_value_option *at;
    uint32_t count, room;
};

struct plan_value_bool_pair_list {
    struct plan_value_bool_pair *at;
    uint32_t count, room;
};

struct plan_value_bool_pair_list_bool_pair {
    struct plan_value_bool_pair_list first;
    bool second;
};

struct plan_value_bool_pair_list_bool_pair_option {
    bool some;
    struct plan_value_bool_pair_list_bool_pair value;
};

struct plan_value_bool_pair {
    struct plan_value first;
    bool second;
};

struct plan_code_u32_option_pair_option {
    bool some;
    struct plan_code_u32_option_pair value;
};

struct opcode_u64_pair_option_u32_slice_pair_x2_pair {
    struct opcode_u64_pair_option first;
    struct u32_slice_pair_x2 second;
};

struct opcode_u64_pair_option_u32_slice_pair_x2_pair_option {
    bool some;
    struct opcode_u64_pair_option_u32_slice_pair_x2_pair value;
};

struct event_kind_x5 {
    enum event_kind at[5];
};

struct u32_bindings_row_pair_list {
    struct u32_bindings_row_pair *at;
    uint32_t count, room;
};

struct slice_u32_plan_value_triple_list {
    struct slice_u32_plan_value_triple *at;
    uint32_t count, room;
};

struct slice_u32_plan_value_triple {
    struct slice first;
    uint32_t second;
    struct plan_value third;
};

struct slice_plan_value_list_u32_plan_value_tuple_list {
    struct slice_plan_value_list_u32_plan_value_tuple *at;
    uint32_t count, room;
};

struct slice_plan_value_list_u32_plan_value_tuple {
    struct slice first;
    struct plan_value_list second;
    uint32_t third;
    struct plan_value fourth;
};

struct plan_value_option_plan_value_list_pair {
    struct plan_value_option first;
    struct plan_value_list second;
};

struct plan_ref_writes_range_pair {
    const struct plan *first;
    struct writes_range second;
};

struct plan_ref_writes_range_pair_option {
    bool some;
    struct plan_ref_writes_range_pair value;
};

struct plan_value_option_size_set_pair {
    struct plan_value_option first;
    struct size_set second;
};

struct stack_member_kind_u16_pair {
    enum stack_member_kind first;
    uint16_t second;
};

struct stack_member_kind_u16_pair_option {
    bool some;
    struct stack_member_kind_u16_pair value;
};

struct u16_stdlib_pair_list {
    struct u16_stdlib_pair *at;
    uint32_t count, room;
};

struct u16_stdlib_pair {
    uint16_t first;
    enum stdlib second;
};

struct code_bytes_reader {
    struct u8_list (*call)(void *context, struct plan_code);
    void *context;
};

struct bool_code_bytes_reader_pair {
    bool first;
    struct code_bytes_reader second;
};

struct bool_bool_bool_plan_value_slice_option_tuple {
    bool first;
    bool second;
    bool third;
    struct plan_value fourth;
    struct slice_option fifth;
};

struct bool_bool_bool_plan_value_slice_option_tuple_option {
    bool some;
    struct bool_bool_bool_plan_value_slice_option_tuple value;
};

struct bool_bool_bool_plan_value_option_slice_option_tuple {
    bool first;
    bool second;
    bool third;
    struct plan_value_option fourth;
    struct slice_option fifth;
};

struct bool_bool_bool_plan_value_option_slice_option_tuple_option {
    bool some;
    struct bool_bool_bool_plan_value_option_slice_option_tuple value;
};

struct u32_plan_value_list_size_option_triple {
    uint32_t first;
    struct plan_value_list second;
    struct size_option third;
};

struct plan_value_f64_pair {
    struct plan_value first;
    double second;
};

struct plan_value_f64_pair_option {
    bool some;
    struct plan_value_f64_pair value;
};

struct bool_u32_pair_plan_value_bool_pair_list_shared_map {
    struct bool_u32_pair_plan_value_bool_pair_list_shared_map_entry *at;
    uint32_t count, room;
};

struct plan_value_bool_pair_list_option {
    bool some;
    struct plan_value_bool_pair_list value;
};

struct plan_value_list_list {
    struct plan_value_list *at;
    uint32_t count, room;
};

struct u64_u32_plan_value_pair_list_pair_list {
    struct u64_u32_plan_value_pair_list_pair *at;
    uint32_t count, room;
};

struct u64_u32_plan_value_pair_list_pair {
    uint64_t first;
    struct u32_plan_value_pair_list second;
};

struct u64_str_id_map {
    struct u64_str_id_map_entry *at;
    uint32_t count, room;
};

struct handlers_row_option {
    bool some;
    struct handlers_row value;
};

struct slice_plan_value_pair_list {
    struct slice_plan_value_pair *at;
    uint32_t count, room;
};

struct slice_plan_value_pair {
    struct slice first;
    struct plan_value second;
};

struct slice_plan_value_pair_option {
    bool some;
    struct slice_plan_value_pair value;
};

struct event_kind_x2 {
    enum event_kind at[2];
};

struct plan_value_option_x2 {
    struct plan_value_option at[2];
};

struct event_kind_slice_plan_value_triple {
    enum event_kind first;
    struct slice second;
    struct plan_value third;
};

struct event_kind_slice_plan_value_triple_option {
    bool some;
    struct event_kind_slice_plan_value_triple value;
};

struct event_kind_event_kind_pair {
    enum event_kind first;
    enum event_kind second;
};

struct size_plan_value_pair_option_option {
    bool some;
    struct size_plan_value_pair_option value;
};

struct plan_value_x3 {
    struct plan_value at[3];
};

struct event_kind_list {
    enum event_kind *at;
    uint32_t count, room;
};

struct slice_event_kind_list_pair {
    struct slice first;
    struct event_kind_list second;
};

struct slice_event_kind_list_pair_option {
    bool some;
    struct slice_event_kind_list_pair value;
};

struct u32_plan_value_ref_pair {
    uint32_t first;
    const struct plan_value *second;
};

struct u32_plan_value_ref_pair_option {
    bool some;
    struct u32_plan_value_ref_pair value;
};

struct region_kind_list {
    enum region_kind *at;
    uint32_t count, room;
};

struct surface_args_mode_list {
    enum surface_args_mode *at;
    uint32_t count, room;
};

struct render_policy_list {
    enum render_policy *at;
    uint32_t count, room;
};

struct type_kind_list {
    enum type_kind *at;
    uint32_t count, room;
};

struct activate_policy_list {
    enum activate_policy *at;
    uint32_t count, room;
};

struct paint_policy_list {
    enum paint_policy *at;
    uint32_t count, room;
};

struct stack_member_kind_list {
    enum stack_member_kind *at;
    uint32_t count, room;
};

struct stdlib_list {
    enum stdlib *at;
    uint32_t count, room;
};

struct route_param_kind_list {
    enum route_param_kind *at;
    uint32_t count, room;
};

struct route_presentation_list {
    enum route_presentation *at;
    uint32_t count, room;
};

struct generated_mutation_mode_list {
    enum generated_mutation_mode *at;
    uint32_t count, room;
};

struct binding_kind_list {
    enum binding_kind *at;
    uint32_t count, room;
};

struct event_kind_slice_pair_list {
    struct event_kind_slice_pair *at;
    uint32_t count, room;
};

struct size_plan_value_map_entry {
    size_t key;
    struct plan_value value;
};

struct u32_u16_pair_bindings_row_map_entry {
    struct u32_u16_pair key;
    struct bindings_row value;
};

struct slice_u32_plan_value_map_map_entry {
    struct slice key;
    struct u32_plan_value_map value;
};

struct u32_plan_value_map_entry {
    uint32_t key;
    struct plan_value value;
};

struct u32_u64_plan_value_list_pair_map_entry {
    uint32_t key;
    struct u64_plan_value_list_pair value;
};

struct u32_component_slots_row_ref_list_map_entry {
    uint32_t key;
    struct component_slots_row_ref_list value;
};

struct u32_u32_pair_component_uses_row_ref_list_map_entry {
    struct u32_u32_pair key;
    struct component_uses_row_ref_list value;
};

struct u8_list_asm_expansion_list_map_entry {
    struct u8_list key;
    struct asm_expansion_list value;
};

struct slice_str_id_map_entry {
    struct slice key;
    struct str_id value;
};

struct u8_list_plan_code_map_entry {
    struct u8_list key;
    struct plan_code value;
};

struct type_kind_u32_option_u32_u32_str_id_u32_tuple_u32_map_entry {
    struct type_kind_u32_option_u32_u32_str_id_u32_tuple key;
    uint32_t value;
};

struct str_id_list_u32_map_entry {
    struct str_id_list key;
    uint32_t value;
};

struct bool_slice_pair_plan_code_map_entry {
    struct bool_slice_pair key;
    struct plan_code value;
};

struct str_id_size_map_entry {
    struct str_id key;
    size_t value;
};

struct size_u64_pair_u8_list_plan_value_pair_list_map_entry {
    struct size_u64_pair key;
    struct u8_list_plan_value_pair_list value;
};

struct bool_u32_pair_plan_value_bool_pair_list_shared_map_entry {
    struct bool_u32_pair key;
    struct plan_value_bool_pair_list *value;
};

struct u64_str_id_map_entry {
    uint64_t key;
    struct str_id value;
};

#include "support.h"
#include "debug.h"

// ---- exact-plan/out/account_collection.rs ---

// The digest of an account origin envelope.
enum : uint64_t { ACCOUNT_ORIGIN_DIGEST = 16859081972234753611ull };
// Seal an account's sole-copy rows at sign-out.
enum : uint8_t { ACCOUNT_POLICY_KEEP_SEALED = 0 };
extern const struct size_list ACCOUNT_BLOCK_ORDER;
void account_partition_write_fields(struct account_partition self, struct bytes_writer *w);
// ---- exact-plan/out/collection.rs ---

// The selected envelope schema digest.
enum : uint64_t { DIGEST = 11779518794181598447ull };
// The selected envelope magic.
extern const struct u8_x4 *const COLLECTION_MAGIC;
// Origin authority.
enum : uint8_t { ORIGIN = 0 };
// Ascending order by the declared key.
enum : uint8_t { KEY_ASCENDING = 0 };
// The digest for an origin with a projected order.
enum : uint64_t { ORIGIN_ORDER_DIGEST = 4841994569282658160ull };
enum : uint8_t { COLLECTION_EACH = 255 };
// The digest of an envelope whose declaration is served.
enum : uint64_t { SERVED_DIGEST = 5597301231314212669ull };
// The digest of an envelope whose served declaration uses extended forms.
enum : uint64_t { SERVED_EXTENDED_DIGEST = 18383001454997834236ull };
// Served authority: the rows come from a declared source.
enum : uint8_t { SERVED = 2 };
// Order by the position the server served.
enum : uint8_t { SERVED_ORDER = 1 };
bool collection_operation_read(struct bytes_reader *r, enum collection_operation *out, struct plan_error *error);
bool collection_declaration_read_fields(struct bytes_reader *r, struct slice name, struct served_part_option served, struct collection_declaration *out, struct plan_error *error);
void collection_declaration_write_fields(const struct collection_declaration *self, struct bytes_writer *w);
bool write_site_read_fields(struct bytes_reader *r, struct write_site *out, struct plan_error *error);
void write_site_write_fields(const struct write_site *self, struct bytes_writer *w);
bool served_part_read_fields(struct bytes_reader *r, bool extended, struct served_part *out, struct plan_error *error);
void served_part_write_fields(const struct served_part *self, struct bytes_writer *w, bool extended);
bool origin_order_read_fields(struct bytes_reader *r, struct origin_order *out, struct plan_error *error);
void origin_order_write_fields(const struct origin_order *self, struct bytes_writer *w);
enum : size_t { SITE_WIDTH = 25 };
extern const struct bool_list OPT_HEADER_STRINGS;
extern const struct size_list HEADER_SLOT_BITS;
extern const struct size_list ROW_WIDTHS;
enum : size_t { COLLECTION_TYPES = 0 };
enum : size_t { TYPES_KIND = 0 };
enum : size_t { TYPES_FIELDS = 5 };
enum : size_t { COLLECTION_FIELDS = 1 };
enum : size_t { FIELDS_TY = 4 };
enum : size_t { COLLECTION_SLOTS = 6 };
enum : size_t { SLOTS_OWNER = 16 };
enum : size_t { COLLECTION_MUTATIONS = 9 };
enum : size_t { MUTATIONS_SLOT = 4 };
enum : size_t { COLLECTION_WRITES = 21 };
enum : size_t { WRITES_SLOT = 0 };
enum : size_t { COLLECTION_ACTIONS = 19 };
enum : size_t { ACTIONS_BODY = 20 };
enum : size_t { COLLECTION_REGIONS = 24 };
enum : size_t { REGIONS_KIND = 0 };
enum : size_t { REGIONS_PARENT = 1 };
enum : size_t { COLLECTION_NODES = 28 };
enum : size_t { NODES_NODE_TYPE = 0 };
enum : uint8_t { LIST_NODE = 4 };
enum : uint16_t { VIRTUALIZED_PROP = 37 };
enum : uint16_t { ESTIMATED_ITEM_HEIGHT_PROP = 79 };
// ---- exact-plan/out/format.rs ---

// Compatibility digest of the Format-7 core plan ABI (`LLP 1248` D4).
enum : uint64_t { FORMAT_DIGEST = 22033026387234131ull };
// The format version the digest was computed under.
enum : uint32_t { FORMAT_VERSION = 7 };
// Additional formatDate styles, in mask order.
extern const struct slice_list GENERATED_DATE_STYLES;
// Maximum rows a single Format-7 table directory entry can encode (24-bit count, `LLP 1248` D4).
enum : uint32_t { MAX_TABLE_ROWS = 16777215 };
// `header_mask` bit 6 signaling the optional Format-7 `EXT_FEATURES` block (`0 B` when unset).
enum : uint8_t { HEADER_EXT_FEATURES = 64 };
// `header_mask` bit 7 signaling an explicit non-zero `compiler_identity: u64` (`0 B` when 0).
enum : uint8_t { HEADER_COMPILER_IDENTITY = 128 };
// Exclusive upper bound for wire IDs, including unlinked tables.
enum : size_t { COUNT = 79 };
// Table ID for `types`.
enum : uint8_t { TABLE_ID_TYPES = 0 };
// Table ID for `fields`.
enum : uint8_t { TABLE_ID_FIELDS = 1 };
// Table ID for `families`.
enum : uint8_t { TABLE_ID_FAMILIES = 3 };
// Table ID for `stacks`.
enum : uint8_t { STACKS = 4 };
// Table ID for `stack_members`.
enum : uint8_t { STACK_MEMBERS = 5 };
// Table ID for `slots`.
enum : uint8_t { TABLE_ID_SLOTS = 6 };
// Table ID for `resources`.
enum : uint8_t { RESOURCES = 8 };
// Table ID for `mutations`.
enum : uint8_t { TABLE_ID_MUTATIONS = 9 };
// Table ID for `sources`.
enum : uint8_t { SOURCES = 12 };
// Table ID for `fetches`.
enum : uint8_t { TABLE_ID_FETCHES = 15 };
// Table ID for `module_events`.
enum : uint8_t { TABLE_ID_MODULE_EVENTS = 16 };
// Table ID for `source_params`.
enum : uint8_t { SOURCE_PARAMS = 18 };
// Table ID for `actions`.
enum : uint8_t { TABLE_ID_ACTIONS = 19 };
// Table ID for `writes`.
enum : uint8_t { TABLE_ID_WRITES = 21 };
// Table ID for `timers`.
enum : uint8_t { TABLE_ID_TIMERS = 22 };
// Table ID for `sequences`.
enum : uint8_t { SEQUENCES = 23 };
// Table ID for `regions`.
enum : uint8_t { TABLE_ID_REGIONS = 24 };
// Table ID for `surfaces`.
enum : uint8_t { SURFACES = 27 };
// Table ID for `nodes`.
enum : uint8_t { TABLE_ID_NODES = 28 };
// Table ID for `bindings`.
enum : uint8_t { BINDINGS = 30 };
// Table ID for `handlers`.
enum : uint8_t { TABLE_ID_HANDLERS = 32 };
// Table ID for `routes`.
enum : uint8_t { TABLE_ID_ROUTES = 33 };
// Table ID for `profiles`.
enum : uint8_t { TABLE_ID_PROFILES = 36 };
// Table ID for `theme`.
enum : uint8_t { TABLE_ID_THEME = 37 };
// Table ID for `axes`.
enum : uint8_t { TABLE_ID_AXES = 39 };
// Table ID for `hatches`.
enum : uint8_t { HATCHES = 41 };
// Table ID for `locales`.
enum : uint8_t { LOCALES = 44 };
// Table ID for `route_params`.
enum : uint8_t { ROUTE_PARAMS = 49 };
// Table ID for `resource_pages`.
enum : uint8_t { RESOURCE_PAGES = 59 };
// Table ID for `field_defaults`.
enum : uint8_t { TABLE_ID_FIELD_DEFAULTS = 66 };
// Table ID for `functions`.
enum : uint8_t { TABLE_ID_FUNCTIONS = 69 };
// Table ID for `date_styles`.
enum : uint8_t { TABLE_ID_DATE_STYLES = 75 };
// Record field literals.
extern const unsigned __int128 DEFAULT_MASK;
// HTTP refusal field selection.
extern const unsigned __int128 REFUSAL_MASK;
// Shared arithmetic function bodies.
extern const unsigned __int128 FUNCTION_MASK;
// Sources declared `live`.
extern const unsigned __int128 LIVE_MASK;
// Limits on one request.
extern const unsigned __int128 TIMEOUT_MASK;
// Mask admitting delays evaluated at arm time.
extern const unsigned __int128 TIMER_MASK;
// Mask admitting mutation failure handlers.
extern const unsigned __int128 FAILURE_MASK;
// Mask admitting core tables and the selected base extensions.
extern const unsigned __int128 BASE_MASK;
// Mask admitting paginated resource tables (LLP 1262).
extern const unsigned __int128 PAGINATED_MASK;
// Mask admitting Slice-A component and typed-route optional tables.
extern const unsigned __int128 COMPONENT_MASK;
// Mask admitting Slice-B closed-interface component-frames optional tables (`LLP 1243.002`).
extern const unsigned __int128 FRAMES_MASK;
// Mask admitting every optional-ABI table negotiated via `EXT_FEATURES`.
extern const unsigned __int128 OPTIONAL_MASK;
// Mask admitting every declared plan table.
extern const unsigned __int128 ALL_MASK;
// Static name of a declared table id, or `"unknown"`.
struct slice table_id_name(uint8_t id);
// Per-table schema digest for optional-table negotiation in `EXT_FEATURES` (`LLP 1248` D4).
uint64_t table_id_table_digest(uint8_t id);
// Every value, in wire order.
extern const struct activate_policy_list ACTIVATE_POLICY_ALL;
// From the wire ordinal.
struct activate_policy_option activate_policy_from_wire(uint8_t v);
// The declared name.
struct slice activate_policy_name(enum activate_policy self);
// Every value, in wire order.
extern const struct binding_kind_list BINDING_KIND_ALL;
// From the wire ordinal.
struct binding_kind_option binding_kind_from_wire(uint8_t v);
// Every value, in wire order.
extern const struct event_kind_list EVENT_KIND_ALL;
// From the wire ordinal.
struct event_kind_option event_kind_from_wire(uint8_t v);
// The declared name.
struct slice event_kind_name(enum event_kind self);
// From the declared name.
struct event_kind_option event_kind_from_name(struct slice s);
// Every value, in wire order.
extern const struct generated_mutation_mode_list GENERATED_MUTATION_MODE_ALL;
// From the wire ordinal.
struct generated_mutation_mode_option generated_mutation_mode_from_wire(uint8_t v);
// The declared name.
struct slice generated_mutation_mode_name(enum generated_mutation_mode self);
// Every value, in wire order.
extern const struct paint_policy_list PAINT_POLICY_ALL;
// From the wire ordinal.
struct paint_policy_option paint_policy_from_wire(uint8_t v);
// The declared name.
struct slice paint_policy_name(enum paint_policy self);
// Every value, in wire order.
extern const struct region_kind_list REGION_KIND_ALL;
// From the wire ordinal.
struct region_kind_option region_kind_from_wire(uint8_t v);
// The declared name.
struct slice region_kind_name(enum region_kind self);
// Every value, in wire order.
extern const struct render_policy_list RENDER_POLICY_ALL;
// From the wire ordinal.
struct render_policy_option render_policy_from_wire(uint8_t v);
// The declared name.
struct slice render_policy_name(enum render_policy self);
// Every value, in wire order.
extern const struct route_param_kind_list ROUTE_PARAM_KIND_ALL;
// From the wire ordinal.
struct route_param_kind_option route_param_kind_from_wire(uint8_t v);
// The declared name.
struct slice route_param_kind_name(enum route_param_kind self);
// Every value, in wire order.
extern const struct route_presentation_list ROUTE_PRESENTATION_ALL;
// From the wire ordinal.
struct route_presentation_option route_presentation_from_wire(uint8_t v);
// The declared name.
struct slice route_presentation_name(enum route_presentation self);
// Every value, in wire order.
extern const struct stack_member_kind_list STACK_MEMBER_KIND_ALL;
// From the wire ordinal.
struct stack_member_kind_option stack_member_kind_from_wire(uint8_t v);
// The declared name.
struct slice stack_member_kind_name(enum stack_member_kind self);
// Every value, in wire order.
extern const struct surface_args_mode_list SURFACE_ARGS_MODE_ALL;
// From the wire ordinal.
struct surface_args_mode_option surface_args_mode_from_wire(uint8_t v);
// The declared name.
struct slice surface_args_mode_name(enum surface_args_mode self);
// Every value, in wire order.
extern const struct type_kind_list TYPE_KIND_ALL;
// From the wire ordinal.
struct type_kind_option type_kind_from_wire(uint8_t v);
// The declared name.
struct slice type_kind_name(enum type_kind self);
// From the declared name.
struct type_kind_option type_kind_from_name(struct slice s);
// Every value, in wire order.
extern const struct stdlib_list STDLIB_ALL;
// From the wire ordinal.
struct stdlib_option stdlib_from_wire(uint8_t v);
// The declared name.
struct slice stdlib_name(enum stdlib self);
// From the declared name.
struct stdlib_option stdlib_from_name(struct slice s);
struct type_kind_detail_pair_option stdlib_fixed_result(enum stdlib self, const struct plan *plan, struct type_kind_detail_pair_option (*pop)(void *context), void *context);
// The plan's argument count: the declared parameters, then the format locale, platform or page
// language when the compiler supplies one.
size_t stdlib_arity(enum stdlib self);
// Whether the compiler supplies the format locale last.
bool stdlib_localized(enum stdlib self);
// Whether the compiler supplies the platform last.
bool stdlib_platform(enum stdlib self);
// Whether the compiler supplies the page language last.
bool stdlib_paged(enum stdlib self);
// Declared parameter types, as the table spells them.
struct slice_list stdlib_params(enum stdlib self);
// The fewest arguments a call may write: the trailing optional ones are filled with
// `Stdlib::defaults` (LLP 1088 D2).
size_t stdlib_min_arity(enum stdlib self);
// The values the trailing optional parameters take when a call omits them.
struct stdlib_default_list stdlib_defaults(enum stdlib self);
// The defaults a call of `given` arguments leaves for the parameters it omits.
struct stdlib_default_list stdlib_omitted(enum stdlib self, size_t given);
// Declared return type, as the table spells it.
struct slice stdlib_returns(enum stdlib self);
void opcode_debug(struct builder *b, enum opcode self);
// Wire slots, including gaps for unlinked instructions.
enum : size_t { OPCODE_WIRE_COUNT = 66 };
// Every opcode, in wire order.
extern const struct opcode_list OPCODE_ALL;
// From the wire byte.
struct opcode_option opcode_from_wire(uint8_t v);
// Whether the instruction reads the `resource_pages` table.
bool opcode_requires_pages(enum opcode self);
// The operand layout.
struct generated_operand_list opcode_operands(enum opcode self);
size_t rows_bindings_bucket(struct bindings_row row, size_t len);
struct size_list rows_bindings_probes(struct bindings_row row, size_t len);
struct rows_bindings rows_bindings_new(size_t count);
bool rows_bindings_grow_slots(struct rows_bindings *self);
void rows_bindings_push(struct rows_bindings *self, struct bindings_row row);
struct u16_option rows_bindings_intern(struct rows_bindings *self, struct bindings_row row);
struct bindings_row_list rows_bindings_finish(struct rows_bindings self);
// A collision only costs a miss. Zero slots bypass the cache.
struct binding_cache_size binding_cache_size_new(size_t count);
// Forget positions when a pass moves to the next page.
void binding_cache_size_clear(struct binding_cache_size *self);
// Reuse a fact only for the same property, written bit and expression range.
size_t binding_cache_size_get_or_insert_with(struct binding_cache_size *self, struct bindings_row row, size_t (*make)(void *context), void *context);
// The row ids in the run.
struct u32_list fields_range_iter(struct fields_range self);
// Whether the run is empty.
bool fields_range_is_empty(struct fields_range self);
// The row ids in the run.
struct u32_list faces_range_iter(struct faces_range self);
// The row ids in the run.
struct u32_list stack_members_range_iter(struct stack_members_range self);
// The row ids in the run.
struct u32_list slots_range_iter(struct slots_range self);
// The row ids in the run.
struct u32_list derives_range_iter(struct derives_range self);
// The row ids in the run.
struct u32_list mutation_refreshes_range_iter(struct mutation_refreshes_range self);
// Whether the run is empty.
bool mutation_refreshes_range_is_empty(struct mutation_refreshes_range self);
// The row ids in the run.
struct u32_list args_range_iter(struct args_range self);
// Whether the run is empty.
bool args_range_is_empty(struct args_range self);
// Whether the run is empty.
bool fetch_parts_range_is_empty(struct fetch_parts_range self);
// The row ids in the run.
struct u32_list source_params_range_iter(struct source_params_range self);
// The row ids in the run.
struct u32_list actions_range_iter(struct actions_range self);
// The row ids in the run.
struct u32_list params_range_iter(struct params_range self);
// The row ids in the run.
struct u32_list writes_range_iter(struct writes_range self);
// Whether the run is empty.
bool writes_range_is_empty(struct writes_range self);
// The row ids in the run.
struct u32_list arms_range_iter(struct arms_range self);
// The row ids in the run.
struct u32_list surface_args_range_iter(struct surface_args_range self);
enum : size_t { NODES_ROW_WIDTH = 33 };
struct nodes_row nodes_row_read(struct u8_list bytes);
// The row ids in the run.
struct u32_list bindings_range_iter(struct bindings_range self);
// Whether the run is empty.
bool bindings_range_is_empty(struct bindings_range self);
enum : size_t { BINDINGS_ROW_WIDTH = 12 };
struct bindings_row bindings_row_read(struct u8_list bytes);
// The row ids in the run.
struct u32_list handlers_range_iter(struct handlers_range self);
// Whether the run is empty.
bool handlers_range_is_empty(struct handlers_range self);
// The row ids in the run.
struct u32_list component_use_actions_range_iter(struct component_use_actions_range self);
// Magic at byte 0 of an encoded plan.
extern const struct u8_x4 *const GENERATED_MAGIC;
// Admission counts for the linked tables and pools.
struct slice_size_pair_x82 plan_section_counts(const struct plan *self);
// One `types` row by validated id.
const struct types_row *plan_type(const struct plan *self, uint32_t id);
// One `fields` row by validated id.
const struct fields_row *plan_field(const struct plan *self, uint32_t id);
// One `faces` row by validated id.
const struct faces_row *plan_face(const struct plan *self, uint32_t id);
// One `families` row by validated id.
const struct families_row *plan_familie(const struct plan *self, uint32_t id);
// One `stacks` row by validated id.
const struct stacks_row *plan_stack(const struct plan *self, uint32_t id);
// One `stack_members` row by validated id.
const struct stack_members_row *plan_stack_member(const struct plan *self, uint32_t id);
// One `slots` row by validated id.
const struct slots_row *plan_slot(const struct plan *self, uint32_t id);
// One `derives` row by validated id.
const struct derives_row *plan_derive(const struct plan *self, uint32_t id);
// One `resources` row by validated id.
const struct resources_row *plan_resource(const struct plan *self, uint32_t id);
// One `mutations` row by validated id.
const struct mutations_row *plan_mutation(const struct plan *self, uint32_t id);
// One `mutation_refreshes` row by validated id.
const struct mutation_refreshes_row *plan_mutation_refreshe(const struct plan *self, uint32_t id);
// One `args` row by validated id.
const struct args_row *plan_arg(const struct plan *self, uint32_t id);
// One `sources` row by validated id.
const struct sources_row *plan_source(const struct plan *self, uint32_t id);
// One `source_params` row by validated id.
const struct source_params_row *plan_source_param(const struct plan *self, uint32_t id);
// One `actions` row by validated id.
const struct actions_row *plan_action(const struct plan *self, uint32_t id);
// One `params` row by validated id.
const struct params_row *plan_param(const struct plan *self, uint32_t id);
// One `writes` row by validated id.
const struct writes_row *plan_write(const struct plan *self, uint32_t id);
// One `timers` row by validated id.
const struct timers_row *plan_timer(const struct plan *self, uint32_t id);
// One `sequences` row by validated id.
const struct sequences_row *plan_sequence(const struct plan *self, uint32_t id);
// One `regions` row by validated id.
const struct regions_row *plan_region(const struct plan *self, uint32_t id);
// One `arms` row by validated id.
const struct arms_row *plan_arm(const struct plan *self, uint32_t id);
// One `surface_args` row by validated id.
const struct surface_args_row *plan_surface_arg(const struct plan *self, uint32_t id);
// One `surfaces` row by validated id.
const struct surfaces_row *plan_surface(const struct plan *self, uint32_t id);
// One `nodes` row by validated id.
struct nodes_row plan_node(const struct plan *self, uint32_t id);
// One `bindings` row by validated id.
struct bindings_row plan_binding(const struct plan *self, uint32_t id);
// One `handlers` row by validated id.
const struct handlers_row *plan_handler(const struct plan *self, uint32_t id);
// One `component_defs` row by validated id.
const struct component_defs_row *plan_component_def(const struct plan *self, uint32_t id);
// One `component_uses` row by validated id.
const struct component_uses_row *plan_component_use(const struct plan *self, uint32_t id);
// One `component_use_actions` row by validated id.
const struct component_use_actions_row *plan_component_use_action(const struct plan *self, uint32_t id);
// One interned string.
struct slice plan_str(const struct plan *self, struct str_id id);
// Contiguous access expands a paged pool once. Prefer `code_at` during execution.
struct u8_list plan_code(const struct plan *self, struct plan_code c);
// The bytes of one data range.
struct u8_list plan_bytes(const struct plan *self, struct bytes b);
// Visit every body lowered to evaluator steps.
void plan_each_step_body(const struct plan *self, void (*f)(void *context, struct plan_code), void *context);
// Visit every code range in the tables when rewriting its pool.
void plan_each_code_mut(struct plan *self, void (*f)(void *context, struct plan_code *), void *context);
// Bitmask of tables that carry at least one row in this plan (`1u128 << table_id::*`).
unsigned __int128 plan_populated_tables_mask(const struct plan *self);
// Whether this plan populates any Slice-B component-frames optional table (`FRAMES_MASK`).
bool plan_uses_frames_format(const struct plan *self);
void plan_write_ext_features(struct bytes_writer *w, unsigned __int128 req_opt_tables);
// Canonical Format-7 encoding: 24-byte prefix, `app_id`, `header_mask`-first conditional header +
// optional `EXT_FEATURES`, `pool_mask`, strictly ascending sparse `(table_id:8, row_count:24)`
// directory, then fixed-width rows for present tables only. Deterministic for equal plans.
struct u8_list plan_encode(const struct plan *self);
// Decode and validate whole, admitting every declared table. Every index, range, code, and data
// reference is checked before the plan is returned; a failure names the row.
bool plan_decode(struct u8_list bytes, struct plan *out, struct plan_error *error);
extern const unsigned __int128 PLAN_SCHEMA_TABLES;
// Check every cross-reference. A compiler-built plan must pass this before it is encoded; a
// decoded plan has passed it.
bool plan_validate(const struct plan *self, struct plan_error *error);
// The tables that every product of this build admits.
extern const unsigned __int128 PLAN_BASE_TABLES;
bool plan_validate_base_rows_in(const struct plan *self, struct u8_list *code, struct jump_checks *scratch, struct plan_error *error);
bool plan_validate_paged_base_rows_in(const struct plan *self, struct u8_list *code, struct jump_checks *scratch, struct plan_error *error);
struct plan_error plan_bad_reference(uint8_t table, size_t row, struct slice field);
struct plan_error plan_unadmitted(uint8_t id);
bool plan_check_code_in(const struct plan *self, struct u8_list *code, struct plan_code c, struct code_error *error);
bool plan_check_ordinary_code_in(const struct plan *self, struct u8_list *code, struct plan_code c, struct jump_checks *scratch, struct code_error *error);
bool plan_check_paged_code_in(const struct plan *self, struct u8_list *code, struct plan_code c, struct jump_checks *scratch, struct code_error *error);
bool plan_check_instructions_in_false(const struct plan *self, struct u8_list *code, struct plan_code c, struct jump_checks *scratch, struct code_error *error);
bool plan_check_instructions_in_true(const struct plan *self, struct u8_list *code, struct plan_code c, struct jump_checks *scratch, struct code_error *error);
// ---- exact-plan/out/paged_collection.rs ---

// The digest of a served envelope with paging.
enum : uint64_t { SERVED_PAGED_DIGEST = 17774879671691173132ull };
extern const struct size_list PAGED_BLOCK_ORDER;
enum : uint8_t { PAGED_BODY_CURSOR = 1 };
enum : uint8_t { PAGED_LINK = 0 };
bool paging_read_fields(struct bytes_reader *r, struct paging *out, struct plan_error *error);
void paging_write_fields(const struct paging *self, struct bytes_writer *w);
// ---- plan/src/answers.rs -----------------------------------------------------------------------

// The other resources in the component of resource `index` that call its function, can have equal
// arguments and answer the same type.
struct size_list plan_answer_peers(const struct plan *self, size_t index);
struct u32_option plan_answer_type(const struct plan *self, const struct resources_row *row);
// A child component's resource is named `resource#instance`, and a root's has no instance.
struct slice_option plan_instance(const struct plan *self, const struct resources_row *row);
// ---- plan/src/asm.rs ---------------------------------------------------------------------------

// Empty.
struct asm_ asm__new(void);
// Current byte offset.
uint32_t asm__position(const struct asm_ *self);
struct asm_ *asm__emit(struct asm_ *self, enum opcode op, struct u8_list tail);
// Emit `op` with `args`, which must match its declared operand layout.
struct asm_ *asm__op(struct asm_ *self, enum opcode op, struct asm_arg_list args);
// Push a number.
struct asm_ *asm__number(struct asm_ *self, double n);
// Push a bool.
struct asm_ *asm__bool(struct asm_ *self, bool b);
// Call a roster function; its arity's worth of arguments are on the stack.
struct asm_ *asm__call(struct asm_ *self, enum stdlib f);
// Call a shared arithmetic function with its arguments on the stack.
struct asm_ *asm__call_fn(struct asm_ *self, uint32_t v);
// Push a string.
struct asm_ *asm__str(struct asm_ *self, struct str_id v);
// Push a slot's value.
struct asm_ *asm__load_slot(struct asm_ *self, uint32_t v);
// Push a derive's value.
struct asm_ *asm__load_derive(struct asm_ *self, uint32_t v);
// Push a resource's value.
struct asm_ *asm__load_resource(struct asm_ *self, uint32_t v);
// Build a record of type `ty` from the top `n` values (n = its field count).
struct asm_ *asm__record(struct asm_ *self, uint32_t v);
// Pop into a slot.
struct asm_ *asm__store_slot(struct asm_ *self, uint32_t v);
// Re-request a resource with its current arguments.
struct asm_ *asm__refresh(struct asm_ *self, uint32_t v);
// Push whether a resource has a request in flight.
struct asm_ *asm__pending_resource(struct asm_ *self, uint32_t v);
// Push whether a mutation has a request in flight.
struct asm_ *asm__pending_mutation(struct asm_ *self, uint32_t v);
// Whether the mutation's most recent send failed.
struct asm_ *asm__failed_mutation(struct asm_ *self, uint32_t v);
// The mutation's most recent failure, or none.
struct asm_ *asm__failure_mutation(struct asm_ *self, uint32_t v);
// Push whether a resource's latest request for its current arguments failed.
struct asm_ *asm__failed_resource(struct asm_ *self, uint32_t v);
// Push `none`, or `some` of why a resource's latest request for its current arguments failed (LLP
// 1109 D3).
struct asm_ *asm__failure_resource(struct asm_ *self, uint32_t v);
// Push whether a resource shows an answer to its current call arguments (LLP 1161.001 D1).
struct asm_ *asm__current_resource(struct asm_ *self, uint32_t v);
// Push an action parameter.
struct asm_ *asm__load_param(struct asm_ *self, uint16_t v);
// Push the `for` item `depth` scopes out.
struct asm_ *asm__load_item(struct asm_ *self, uint16_t v);
// Push the position of the `for` row `depth` scopes out.
struct asm_ *asm__load_index(struct asm_ *self, uint16_t v);
// Push the `match` binding `depth` scopes out.
struct asm_ *asm__load_bound(struct asm_ *self, uint16_t v);
// Replace the record on top with its field `i`.
struct asm_ *asm__field(struct asm_ *self, uint16_t v);
// Build a list from the top `n` values.
struct asm_ *asm__list(struct asm_ *self, uint32_t v);
// A native module's props (LLP 1024 D1): the top `n` (key, value) pairs, keys in canonical order,
// as one JSON object string.
struct asm_ *asm__native_props(struct asm_ *self, uint32_t v);
// Push a copy of local `i`.
struct asm_ *asm__load_local(struct asm_ *self, uint16_t v);
// Emit a command with `n` arguments from the stack.
struct asm_ *asm__command(struct asm_ *self, struct str_id name, uint16_t n);
// Run the framed def's action prop `prop` with `n` arguments from the stack.
struct asm_ *asm__call_action_prop(struct asm_ *self, uint32_t prop, uint16_t n);
// Send a mutation to `source` with `n` arguments from the stack (LLP 1016).
struct asm_ *asm__send(struct asm_ *self, uint32_t m, struct str_id source, uint16_t n);
// Pop into the locals stack.
struct asm_ *asm__bind_local(struct asm_ *self);
// Pop the locals stack.
struct asm_ *asm__drop_local(struct asm_ *self);
// A new unplaced label.
struct label asm__label(struct asm_ *self);
// Place `label` here.
struct asm_ *asm__place(struct asm_ *self, struct label label);
// Unconditional jump.
struct asm_ *asm__jump(struct asm_ *self, struct label label);
// Pop a bool; jump when false.
struct asm_ *asm__jump_if_false(struct asm_ *self, struct label label);
// Peek an option; jump when `none` (the value stays for `Unwrap`).
struct asm_ *asm__jump_if_none(struct asm_ *self, struct label label);
// Pop a list and run the callback body that follows, up to `end`, once per item (LLP 1017.003
// D5): `Map` or `Filter`.
struct asm_ *asm__each_item(struct asm_ *self, enum opcode op, struct label end);
// Emit an operand-free opcode.
struct asm_ *asm__simple(struct asm_ *self, enum opcode op);
// Terminate with `Return` and resolve every jump.
struct u8_list asm__finish(struct asm_ self);
// ---- plan/src/builder.rs -----------------------------------------------------------------------

void body_hasher_mix(struct body_hasher *self, uint64_t word);
// Require the additional calendar labels selected at compile time.
void plan_builder_date_styles(struct plan_builder *self, uint8_t mask);
// Empty, with the identities every plan must carry.
struct plan_builder plan_builder_new(uint64_t kernel_schema_digest, uint64_t compiler_identity);
// Continue building from an existing plan (the bake rewrites resource data).
struct plan_builder plan_builder_from_plan(struct plan plan);
// Intern a string.
struct str_id plan_builder_str(struct plan_builder *self, struct slice s);
// Append an assembled code body, or return the identical one already in the pool.
struct plan_code plan_builder_code(struct plan_builder *self, struct asm_ asm_);
// A one-value code body: the value's literal, then `Return`.
struct plan_code plan_builder_constant(struct plan_builder *self, const struct plan_value *v);
void plan_builder_push_literal(struct plan_builder *self, struct asm_ *asm_, const struct plan_value *v);
// Append a value to the data pool.
struct bytes plan_builder_data(struct plan_builder *self, const struct plan_value *v);
// An empty data reference.
struct bytes plan_builder_no_data(const struct plan_builder *self);
// A primitive type row.
uint32_t plan_builder_primitive(struct plan_builder *self, enum type_kind kind);
// A string restricted to these finite members. String rows with fields carry the members as field
// names (each field has the primitive string type). Equal member lists share one row.
uint32_t plan_builder_string_enum(struct plan_builder *self, struct slice_list values);
// `Option<elem>`.
uint32_t plan_builder_option(struct plan_builder *self, uint32_t elem);
// A list of at most `maximum` elements when a maximum is supplied.
uint32_t plan_builder_list_with_maximum(struct plan_builder *self, uint32_t elem, struct u32_option maximum);
uint32_t plan_builder_push_type(struct plan_builder *self, struct types_row row);
// A declared font family and its faces (LLP 1019 D1–D2).
uint32_t plan_builder_font_family(struct plan_builder *self, struct slice name, struct builder_face_list faces);
// A `@keyframes` rule, its body as CSS text (LLP 1055 D5).
uint32_t plan_builder_keyframes(struct plan_builder *self, struct slice name, struct slice css);
// A declared sound (LLP 1096 D1): its path, its length in frames at its own rate, its channels
// and its digest.
void plan_builder_sound(struct plan_builder *self, struct slice src, uint32_t frames, uint32_t rate, uint8_t channels, struct slice digest);
// A `@color-profile` (LLP 1100 D3): its dashed name, ICC file and rendering intent.
uint32_t plan_builder_color_profile(struct plan_builder *self, struct slice name, struct slice src, struct slice intent);
// A `theme` entry of `kind` (LLP 1121 D3: 0 a colour, 1 a length, 2 a number) that varies by the
// app's axes (D5): its value for every full tuple, in tuple order; `value` is the default's.
uint32_t plan_builder_theme_token(struct plan_builder *self, struct slice name, struct slice role, struct slice value, uint8_t kind, struct slice_list slices);
// One app axis (LLP 1121 D5): its name and values, the first the default.
void plan_builder_axis(struct plan_builder *self, struct slice name, struct slice_list values);
// A dial that changes while the app runs, and the derive that gives its value.
void plan_builder_dial(struct plan_builder *self, struct slice name, uint32_t value, double initial);
// An icon token the plan keeps (LLP 1121 D10): its SF Symbol, the SVG's viewBox and joined `d`,
// and the SVG's path, each empty for none.
void plan_builder_icon(struct plan_builder *self, struct slice name, struct slice sf, struct slice view_box, struct slice path, struct slice svg);
// An ordered CSS font fallback list (one to 64 members).
uint32_t plan_builder_font_stack(struct plan_builder *self, struct stack_member_kind_u32_option_pair_list members);
// A state slot.
uint32_t plan_builder_slot(struct plan_builder *self, struct slice name, uint32_t ty, struct plan_code init);
// One locale's texts, `(key, text)` sorted by key, and its format data (`""` for none); the first
// locale is the base. @ref LLP 1060 D3; LLP 1054.000.003 D6.
uint32_t plan_builder_locale(struct plan_builder *self, struct slice name, bool rtl, struct slice format, struct slice_slice_pair_list texts);
// The root slot holding the resolved locale. @ref LLP 1060 D4.
void plan_builder_set_locale(struct plan_builder *self, uint32_t slot);
// The root slot holding the locale the formatters format in. @ref LLP 1054.000.003 D6.
void plan_builder_set_format(struct plan_builder *self, uint32_t slot);
// A derive.
uint32_t plan_builder_derive(struct plan_builder *self, struct slice name, uint32_t ty, struct plan_code body);
// Mark an executable derive row that evaluates at each read in its owner's frame.
void plan_builder_set_derive_unsettled(struct plan_builder *self, uint32_t id, struct u32_option owner);
// A resource: a data source name, argument expressions, its shape, and an optional compiled
// initial value. With non-empty arguments, also call `set_resource_initial_args` before `finish`
// (LLP 1038 D5).
uint32_t plan_builder_resource(struct plan_builder *self, struct slice name, struct slice source, struct plan_code_list args, uint32_t ty, const struct plan_value *initial);
// Each send names its source and shares this `option<T>` reply slot (LLP 1016).
uint32_t plan_builder_mutation(struct plan_builder *self, struct slice name, uint32_t slot, uint32_t ty);
// The action run after each of `mutation`'s answers lands. Set the mode and the failure action
// first: an action that receives each reply is the second of two rows. Without a failure action
// it is the first one too.
void plan_builder_set_mutation_then(struct plan_builder *self, uint32_t mutation, uint32_t action);
// Bind the private action that receives this send's failure.
void plan_builder_set_mutation_failure(struct plan_builder *self, uint32_t mutation, uint32_t action);
// The scalar type shared by sends and pending reads of this mutation.
void plan_builder_send_key(struct plan_builder *self, uint32_t mutation, uint32_t ty);
// `mutation … queue` (LLP 1092 D1), whose sends wait their turn, or `mutation … parallel` (LLP
// 1161.000 D1), whose sends run together.
void plan_builder_set_mutation_mode(struct plan_builder *self, uint32_t mutation, enum generated_mutation_mode mode);
// Bind refreshes after declaring the resources (LLP 1054.000.000 D1).
void plan_builder_mutation_refreshes(struct plan_builder *self, uint32_t mutation, struct u32_list resources);
// A data-source signature (LLP 1027 D2): the parameter types and the result type every `resource`
// and `send` naming `name` agree on.
uint32_t plan_builder_source(struct plan_builder *self, struct slice name, struct u32_list params, uint32_t ty);
// A native module's name (LLP 1133.002 D13): `source` is answered by the module through the
// native slot, not by the app's data.
void plan_builder_module(struct plan_builder *self, uint32_t source, struct slice_slice_pair interface, struct slice declared, bool send, bool live, struct slice request, struct slice sync, struct slice substitute);
// Select a fallback JSON member for this HTTP source's status failures.
void plan_builder_refusal(struct plan_builder *self, uint32_t source, struct slice field);
// Keep this HTTP source's answers up to date while a resource reads them.
void plan_builder_live(struct plan_builder *self, uint32_t source);
// A source declared in Contract (LLP 1162.001): the runner answers `source` with one HTTP
// request. `params` are its parameters' names, in order; `headers` its request headers as
// written; `body` is empty, `json` or `graphql`.
void plan_builder_fetch(struct plan_builder *self, uint32_t source, struct slice method, struct slice url, struct slice origin, struct slice_list params, struct slice_slice_pair_list headers, struct slice body, struct slice document, struct slice pointer);
// A native module's event the root hears (LLP 1133.004 D6): `action` runs with its arguments.
void plan_builder_module_event(struct plan_builder *self, struct slice_slice_pair interface, struct slice declared, uint32_t action, struct slice raised, uint32_t hold, uint32_t budget);
// A `tool` line (LLP 1111 D2): `[additive, idempotent, closed]`, and the derives of `[returns,
// fails, available]`. Its face is the app pass's (`Plan::set_tool_face`).
void plan_builder_tool(struct plan_builder *self, struct slice name, struct slice consequence, struct bool_x3 arg3, struct slice description, uint32_t action, struct u32_option_x3 arg6);
// A run of argument expressions, shared with an equal run.
struct args_range plan_builder_args(struct plan_builder *self, struct plan_code_list exprs);
// One dispatch that either opens a picker or returns its selection.
void plan_builder_route_result(struct plan_builder *self, uint32_t action, struct u32_option receiver, struct args_range args);
// An action: parameters, the slots it writes, and its body.
uint32_t plan_builder_action(struct plan_builder *self, struct slice name, struct slice_u32_pair_list params, struct u32_list writes, struct plan_code body);
// A sequence with its gate, key, playback arguments and end action (LLP 1125 D2).
uint32_t plan_builder_sequence(struct plan_builder *self, struct sequences_row row);
// A region under `parent` (or an arm root when `parent` is `None`), with `arm_count` arms
// allocated. Returns the region and its arms.
struct u32_u32_list_pair plan_builder_region(struct plan_builder *self, enum region_kind kind, struct u32_option parent, struct u32_option arm, uint32_t order, struct plan_code subject, struct plan_code key, uint32_t arm_count);
// A canvas node's surface binding: the surface's name in the app's GPU module and its argument
// expressions (LLP 1009 D3).
uint32_t plan_builder_surface(struct plan_builder *self, struct slice name, struct slice_plan_code_pair_list args);
// A node with its bindings, handlers, and (for a canvas) its surface.
uint32_t plan_builder_node(struct plan_builder *self, uint8_t node_type, struct u32_option parent, struct u32_option arm, uint32_t order, struct bindings_row_list bindings, struct event_kind_u32_plan_code_list_triple_list handlers, struct u32_option surface);
// Node `id`'s host-known state looks (LLP 1121 D8): each `(state, bindings)`, its rows after
// every binding so far, in node order (the node is the last made) and state order, whatever order
// they came in. `LooksRow::held` and `LooksRow::up` read the state.
void plan_builder_set_looks(struct plan_builder *self, uint32_t id, struct u8_bindings_row_list_pair_list looks);
// Replace a slot's initializer (declared first, filled once every id exists).
void plan_builder_set_slot_init(struct plan_builder *self, uint32_t id, struct plan_code init);
// Make a slot owned by an arm's instance — a `for` row, an `if` or `match` arm: one value per
// instance, created with it, read and written through its frame (LLP 1017 P4c).
void plan_builder_set_slot_owner(struct plan_builder *self, uint32_t id, uint32_t arm);
// Make a root slot initialized at the boot render, after boot settlement: a child's state used
// outside every region.
void plan_builder_set_slot_late(struct plan_builder *self, uint32_t id);
// Mark a root slot persisted (LLP 1116 D5), or not.
void plan_builder_set_slot_persist(struct plan_builder *self, uint32_t id, bool persist);
// Replace a derive's body.
void plan_builder_set_derive_body(struct plan_builder *self, uint32_t id, struct plan_code body);
// Replace a resource's arguments.
void plan_builder_set_resource_args(struct plan_builder *self, uint32_t id, struct args_range args);
// Store the list and its element key as `[list, key]` (LLP 1017.000 P4c).
void plan_builder_set_resource_each(struct plan_builder *self, uint32_t id, struct plan_code list, struct plan_code key);
// Declare pagination in resource order. The identity expression has no parameters and the
// continuation receives the page and optional cursor.
void plan_builder_resource_pages(struct plan_builder *self, uint32_t resource, uint32_t cursor_ty, struct plan_code query_key_expr, struct plan_code next_expr, uint32_t max_pages);
// Set the trailing request-context count, after installing arguments. @ref LLP 1027.005 D6 — zero
// by default; validated against `args.len`.
void plan_builder_set_resource_context(struct plan_builder *self, uint32_t id, uint16_t context);
// A declared `else empty(…)`'s constant (LLP 1054.000.002 D3).
void plan_builder_set_resource_placeholder_value(struct plan_builder *self, uint32_t id, const struct plan_value *v);
// The row whose value shows while `id`'s source hasn't answered (LLP 1048.003 D6).
void plan_builder_set_resource_placeholder(struct plan_builder *self, uint32_t id, uint32_t placeholder);
// Mark a resource whose answer is never kept across launches (LLP 1156.005 D4).
void plan_builder_set_resource_transient(struct plan_builder *self, uint32_t id);
// Keep only successful live publications of this surface reader.
void plan_builder_set_resource_keep(struct plan_builder *self, uint32_t id);
// A resource's `when` (LLP 1161.002 D1): the condition under which it is asked.
void plan_builder_set_resource_gate(struct plan_builder *self, uint32_t id, struct plan_code gate);
// A resource's gate, and when it holds its answer: while `mounts` is false it drops its value and
// every request in flight. For an app's own source that is the gate itself (LLP 1161.002 D2),
// else what mounts the owning component (LLP 1191 S4b).
void plan_builder_set_resource_mount(struct plan_builder *self, uint32_t id, struct plan_code gate, struct plan_code mounts);
// Replace an action's body.
void plan_builder_set_action_body(struct plan_builder *self, uint32_t id, struct plan_code body);
// A compiled-once component declaration (LLP 1191 S4a).
uint32_t plan_builder_component_def(struct plan_builder *self, struct slice name, uint32_t arm, struct derives_range props);
// One use site of a compiled component declaration.
uint32_t plan_builder_component_use(struct plan_builder *self, struct component_uses_row row, struct plan_code_list args);
// Closed-interface frame descriptor for a compiled component def (`LLP 1243.002` D1).
uint32_t plan_builder_component_def_frame(struct plan_builder *self, uint32_t def, struct slots_range slots, struct actions_range action_props);
// Per-use-site action-prop bindings and optional slot arm (`LLP 1243.002` D1).
uint32_t plan_builder_component_use_frame(struct plan_builder *self, uint32_t use_id, struct u32_plan_code_list_pair_list actions, struct u32_option slot_arm);
// One slot yield site inside a compiled component body (`LLP 1243.002` D1).
uint32_t plan_builder_component_slot(struct plan_builder *self, struct component_slots_row row);
// The plan, validated.
bool plan_builder_finish(struct plan_builder self, struct plan *out, struct plan_error *error);
// Read access while building.
const struct plan *plan_builder_plan(const struct plan_builder *self);
// ---- plan/src/builder/defaults.rs --------------------------------------------------------------

// A record type with named fields in order.
uint32_t plan_builder_record(struct plan_builder *self, struct slice name, struct slice_u32_pair_list fields);
// Add a scalar literal to a field of the record just built.
void plan_builder_field_default(struct plan_builder *self, uint32_t field, enum type_kind kind, struct slice text);
// ---- plan/src/builder/functions.rs -------------------------------------------------------------

// A compiled-once Contract `fn`, run by `Opcode::CallFn` with its arguments as locals.
uint32_t plan_builder_function(struct plan_builder *self, uint16_t arity, struct plan_code body);
// Count the scalars in the string on the stack and select its Format 7 extension.
void plan_builder_count_scalars(struct plan_builder *self, struct asm_ *asm_);
// ---- plan/src/builder/routes.rs ----------------------------------------------------------------

// One app-wide query declaration; the lowerer supplies the sorted set.
void plan_builder_query_param(struct plan_builder *self, struct slice name);
// A route in declaration order. @ref LLP 1038 D2.
uint32_t plan_builder_route(struct plan_builder *self, struct slice name, struct slice pattern, struct u32_option parent, bool tab, bool notfound);
// Set a route's presentation and optional comma-separated static sheet detents (`LLP 1209`
// D2/D3).
void plan_builder_set_route_presentation(struct plan_builder *self, uint32_t id, enum route_presentation presentation, struct slice detents);
// Declare one route-scoped typed path or query parameter (`LLP 1209` D2/D4).
uint32_t plan_builder_route_param(struct plan_builder *self, uint32_t route, struct slice name, bool is_query, enum route_param_kind kind, bool identity, bool required, struct slice default_value, struct slice enum_values);
// Declare one static acyclic single-hop redirect rule (`LLP 1209` D1/D2/D4).
uint32_t plan_builder_redirect(struct plan_builder *self, struct slice from_pattern, uint32_t to_route, struct slice param_map, uint32_t status);
// Declare one route guard with optional settled-guard resource dependencies, `pending=` component
// name, and synthesized `@route_hold` slot (`LLP 1212.001` D2).
uint32_t plan_builder_route_guard_full(struct plan_builder *self, uint32_t route, struct plan_code predicate, uint32_t redirect_to, struct slice slot_name, struct u32_list resource_indices, struct slice pending_component, struct u32_option hold_slot);
// Declare an adaptive split column with optional user-resizable pane bounds (`LLP 1212.002` D2).
uint32_t plan_builder_route_split_bounds(struct plan_builder *self, uint32_t route, uint32_t width, uint32_t min_width, uint32_t min_pane, uint32_t max_pane);
// Declare a non-default inbound window targeting policy on a route (`LLP 1212.000` D3).
uint32_t plan_builder_route_window(struct plan_builder *self, uint32_t route, uint32_t policy);
// The source that lists a parameterized route's pages, with its arguments (LLP 1048.000 D2).
void plan_builder_set_route_pages(struct plan_builder *self, uint32_t id, struct slice source, struct plan_value_list args);
// A route's declared render, activation and first-paint policies (LLP 1048.003 D5, LLP 1048.005);
// a route declares none is `client`, activation inferred, painted settled.
void plan_builder_set_route_policy(struct plan_builder *self, uint32_t id, enum render_policy render, enum activate_policy activate, enum paint_policy paint);
// The root slot filled with the launch location. @ref LLP 1038 D2/D5.
void plan_builder_set_router(struct plan_builder *self, uint32_t slot);
// ---- plan/src/builder/runs.rs ------------------------------------------------------------------

// Where an equal run already starts in `rows`, else `run` appended now. `word` folds one row into
// the hash; a run whose hash names a different run is appended, not shared.
uint32_t runs_share_args_row(struct runs *self, struct args_row_list *rows, struct args_row_list run, uint64_t (*word)(const struct args_row *));
// Where an equal run already starts in `rows`, else `run` appended now. `word` folds one row into
// the hash; a run whose hash names a different run is appended, not shared.
uint32_t runs_share_params_row(struct runs *self, struct params_row_list *rows, struct params_row_list run, uint64_t (*word)(const struct params_row *));
// ---- plan/src/builder/sheets.rs ----------------------------------------------------------------

// Request form or page sizing for a modal sheet (LLP 1212 D3).
void plan_builder_route_sheet_size(struct plan_builder *self, uint32_t route, bool form, struct f64_option width);
// Omitted preferences leave the platform defaults in effect (LLP 1212 D3).
void plan_builder_route_sheet_options(struct plan_builder *self, uint32_t route, struct slice undimmed, bool edge_attached, struct bool_option scroll_expands, struct bool_option width_follows);
// Allow a child sheet to join the selected detail on a supporting host.
void plan_builder_route_inspector(struct plan_builder *self, uint32_t route);
// ---- plan/src/builder/timers.rs ----------------------------------------------------------------

// Dispatch `action` after a fixed interval and repeat unless `once` is set.
uint32_t plan_builder_timer(struct plan_builder *self, uint32_t interval_ms, uint32_t action, bool once);
// Dispatch once per presented or virtual frame (LLP 1073).
uint32_t plan_builder_frame_timer(struct plan_builder *self, uint32_t action);
// A keyed action queued after a committed change, without a time delay.
uint32_t plan_builder_change_task(struct plan_builder *self, uint32_t action);
// Set the admission kind and optional waiting bound (LLP 1147).
void plan_builder_set_timer_wait(struct plan_builder *self, uint32_t timer, uint8_t wait, uint32_t max_ms);
// Allow the host to coalesce the wake within this many milliseconds.
void plan_builder_set_timer_tolerance(struct plan_builder *self, uint32_t timer, uint32_t tolerance_ms);
// A task's name, for the agent (LLP 1092 D10).
void plan_builder_set_timer_name(struct plan_builder *self, uint32_t timer, struct slice name);
// Omit the gate or key to leave that input unset (LLP 1092 D7, D9).
void plan_builder_set_timer_gate(struct plan_builder *self, uint32_t timer, struct plan_code_option gate, struct plan_code_option key);
// The delay of a gated or keyed task, evaluated when the task arms.
uint32_t plan_builder_computed_timer(struct plan_builder *self, struct plan_code delay, uint32_t action, bool once);
// The timers `def` owns, one set per mounted instance (`LLP 1243.002` D1).
void plan_builder_component_def_timers(struct plan_builder *self, uint32_t def, struct timers_range timers);
// ---- plan/src/builder/visit_inputs.rs ----------------------------------------------------------

// Link a request to one slot of its visit, in initialization order.
void plan_builder_visit_input(struct plan_builder *self, uint32_t resource, uint32_t slot, bool initial_only);
// ---- plan/src/builder/zones.rs -----------------------------------------------------------------

// Add a set of named TZif rules once, even when several aliases share them.
void plan_builder_time_zones(struct plan_builder *self, struct slice_u8_list_pair_list zones);
// ---- plan/src/bytecode.rs ----------------------------------------------------------------------

// The most values a list, record or option the VM builds may hold, a shared one counted once per
// place it appears: that expanded tree is what equality, shape checks and conversions walk.
enum : uint64_t { BYTECODE_MAX_VALUE_NODES = 16777216 };
// The most string bytes such a value may hold, counted the same way.
enum : uint64_t { BYTECODE_MAX_VALUE_BYTES = 67108864 };
// The deepest such a value may nest: `crate::Value::decode`'s bound.
enum : uint32_t { BYTECODE_MAX_VALUE_DEPTH = 64 };
// The most list steps one evaluation takes (LLP 1017.003 D3).
enum : uint32_t { MAX_LIST_STEPS = 65536 };
// Whether this instruction reads the status of the mutation it names.
bool opcode_reads_mutation(enum opcode self);
// Decode the instruction at `r`.
bool bytecode_decode(struct bytes_reader *r, struct bytecode_instruction *out, struct bytecode_decode_error *error);
// Every instruction of `code` in order, without following jumps; stops after the first malformed
// one.
struct bytecode_instruction_bytecode_decode_error_result_list bytecode_instructions(struct u8_list code);
struct bytecode_instruction_bytecode_decode_error_result_list bytecode_instructions_at(struct u8_list code, size_t pc);
// The single 32-bit operand of a load followed immediately by a return.
struct u32_option bytecode_direct(struct u8_list body, enum opcode load);
// Does the expression return the value on top of the stack unchanged? A helper may drop locals
// and a branch may jump over its alternative. A malformed exit or a backward jump has no answer.
struct bool_option bytecode_returns_value(struct u8_list code, size_t next);
// Every instruction of an owned `crate::CodeSlice` in order without materializing a paged
// bytecode pool.
struct bytecode_instruction_bytecode_decode_error_result_list bytecode_instructions_of(struct u8_list code);
// At the start of a filter callback, recognize `slot.includes(local)` followed immediately by the
// filter's length. The caller checks the receiver type, the item local and that the length is
// inside the enclosing callback.
struct u32_u16_pair_option bytecode_membership_count(struct bytes_reader body, size_t end);
// Accept only the complete expression. A callback that uses the index, captures another cell or
// applies any other operation runs in the VM.
struct page_projection_option bytecode_page_projection(const struct plan *p, struct u8_list body);
// The projection of a settled root derive with a matching list element type.
struct page_projection_option bytecode_page_derive(const struct plan *p, size_t index);
// Follow the calculations that supply an expression, including settled derives, each component
// caller's arguments and captured initializers.
struct bytecode_instruction_bytecode_decode_error_result_list bytecode_input_instructions(const struct plan *plan, struct u8_list code);
struct bytecode_instruction_bytecode_decode_error_result_list bytecode_dependencies(const struct plan *plan, struct u8_list code);
// Assemble the canonical page identity or name the invalid input field (LLP 1262). Lowered bodies
// resolve shadowing and inline calls. Each reactive read contributes its value once, in first-use
// order, including a derive read as a single value. A gate that closes clears the pages itself,
// so its reads are checked and not kept.
bool bytecode_page_query_key(const struct plan *plan, uint32_t resource, struct plan_code next, struct asm_ *out, struct slice *error);
bool bytecode_page_query_key_in(const struct plan *plan, struct u8_list *reader, uint32_t resource, struct plan_code next, struct asm_ *out, struct slice *error);
// ---- plan/src/bytecode/stack.rs ----------------------------------------------------------------

// Check every frame read in a validated expression, including dormant arms. Simple expressions
// need no local stack or table of branch destinations.
bool stack_inputs_in_scope(struct u8_list code, bool (*available)(void *context, enum opcode, size_t), void *context);
// Only link the index when a filter searches a list for its current item.
bool stack_uses_membership_count(const struct plan *plan, struct u8_list code);
// A callback over `[]` or a match on `none` has no payload. An inlined function can use the
// absent input at any parameter type.
bool stack_fits_kind(struct type_kind_detail_pair value, enum type_kind kind);
// A literal has to belong to the destination enum.
bool stack_enum_member(const struct plan *p, uint32_t ty, struct str_id member);
// A typed read may supply any value of its declared type.
bool stack_type_fits(const struct plan *p, uint32_t source, uint32_t target);
struct detail stack_item(const struct plan *p, uint32_t ty);
// The shape a declared value supplies to a bytecode operation.
struct type_kind_detail_pair stack_declared(const struct plan *p, uint32_t ty);
bool stack_branch_equal(const struct stack_branch *self, const struct stack_branch *other);
int stack_branch_compare(const struct stack_branch *self, const struct stack_branch *other);
struct u64_option stack_payload_count(struct bytecode_instruction step, enum type_kind kind);
// Read an index, a declared payload or a homogeneous literal without building a stack. The caller
// checks the frame and any named source.
struct stack_input_option stack_input_direct_payload(const struct plan *p, const struct regions_row *source, enum opcode op, struct stack_input_option (*read)(void *context, enum opcode, uint32_t), void *context);
// The outer kind suffices when selecting a reader for an already checked input.
struct type_kind_option stack_input_kind(struct stack_input self, const struct plan *p);
// A suspended body keeps its mode so the caller can skip scanning it again.
struct expression_option resume_mode(const struct resume *self);
// Check operands, locals and branches in one validated expression. Scalar expressions can
// construct a primitive list or option only as the declared result. Only readers with `PRODUCERS`
// can check computed inputs or suspend a check that needs one. The resolver sees the receiver of
// a guard call and the next byte offset. After `Input::Pending`, resume with the same code and
// types.
struct type_kind_detail_pair_option stack_types_expression_false(struct stack_types *self, const struct plan *plan, struct u8_list code, enum expression mode, struct u32_option expected, struct resume *resume, struct stack_input_option (*resolve)(void *context, struct bytecode_instruction, struct type_kind_detail_pair_option, size_t), void *context);
// Check operands, locals and branches in one validated expression. Scalar expressions can
// construct a primitive list or option only as the declared result. Only readers with `PRODUCERS`
// can check computed inputs or suspend a check that needs one. The resolver sees the receiver of
// a guard call and the next byte offset. After `Input::Pending`, resume with the same code and
// types.
struct type_kind_detail_pair_option stack_types_expression_true(struct stack_types *self, const struct plan *plan, struct u8_list code, enum expression mode, struct u32_option expected, struct resume *resume, struct stack_input_option (*resolve)(void *context, struct bytecode_instruction, struct type_kind_detail_pair_option, size_t), void *context);
struct type_kind_detail_pair_option stack_types_walk_false_false(struct stack_types *self, const struct plan *plan, struct u8_list code, enum expression mode, struct u32_option expected, struct resume *resume, struct stack_input_option (*resolve)(void *context, struct bytecode_instruction, struct type_kind_detail_pair_option, size_t), void *resolve_context, void (*inspect)(void *context, struct bytecode_instruction, struct type_kind_detail_pair_list), void *inspect_context);
struct type_kind_detail_pair_option stack_types_walk_true_false(struct stack_types *self, const struct plan *plan, struct u8_list code, enum expression mode, struct u32_option expected, struct resume *resume, struct stack_input_option (*resolve)(void *context, struct bytecode_instruction, struct type_kind_detail_pair_option, size_t), void *resolve_context, void (*inspect)(void *context, struct bytecode_instruction, struct type_kind_detail_pair_list), void *inspect_context);
// Capture an operand as the payload of a computed list or option.
struct detail stack_types_payload(struct stack_types *self, struct type_kind_detail_pair value);
struct detail stack_types_wrap(struct stack_types *self, struct type_kind_detail_pair value, struct u32_option maximum);
// Recover an element or the absent input of a statically empty container.
struct type_kind_detail_pair_option stack_types_element(const struct stack_types *self, const struct plan *p, struct detail detail);
struct u32_option stack_types_maximum(const struct stack_types *self, const struct plan *p, struct detail value);
// A map preserves the source count. A filter can only reduce it.
struct detail stack_types_mapped(struct stack_types *self, const struct plan *p, struct detail source, struct type_kind_detail_pair result);
// Assignment is directional. A join that can widen a string or list would lose the guarantee the
// receiving slot needs.
bool stack_types_assign(const struct stack_types *self, const struct plan *p, struct type_kind_detail_pair value, uint32_t ty);
// Only a list producer needs computed containers and string domains.
struct type_kind_detail_pair_option stack_types_common_false(struct stack_types *self, const struct plan *p, struct type_kind_detail_pair a, struct type_kind_detail_pair b, bool producer);
// Only a list producer needs computed containers and string domains.
struct type_kind_detail_pair_option stack_types_common_true(struct stack_types *self, const struct plan *p, struct type_kind_detail_pair a, struct type_kind_detail_pair b, bool producer);
// Both arms must supply the same stack shape at a branch target.
bool stack_types_join_false_false(struct stack_types *self, const struct plan *p, struct type_kind_detail_pair_list *stack, struct type_kind_detail_pair_list other, bool producer);
// Both arms must supply the same stack shape at a branch target.
bool stack_types_join_true_false(struct stack_types *self, const struct plan *p, struct type_kind_detail_pair_list *stack, struct type_kind_detail_pair_list other, bool producer);
// Find a common shape for two results, retaining nominal record types.
struct type_kind_detail_pair_option stack_types_combine(struct stack_types *self, const struct plan *p, struct type_kind_detail_pair a, struct type_kind_detail_pair b);
struct type_kind_detail_pair_option stack_types_merge(struct stack_types *self, const struct plan *p, struct type_kind_detail_pair a, struct type_kind_detail_pair b, uint32_t depth);
// Check a list, record or option constructor before consuming its operands.
struct type_kind_detail_pair_option stack_types_construct(struct stack_types *self, const struct plan *p, enum opcode op, uint64_t arg, struct type_kind_detail_pair_list *stack);
struct type_kind_detail_pair_option stack_types_simple(const struct stack_types *self, const struct plan *p, struct type_kind_detail_pair value);
struct type_kind_detail_pair_option stack_types_limit(struct stack_types *self, const struct plan *p, struct type_kind_detail_pair value, struct u32_option maximum);
// Check argument shapes in wire order. Only a successful call consumes stack entries. The
// evaluator checks value constraints such as lengths.
struct type_kind_detail_pair_option stack_types_call(struct stack_types *self, const struct plan *p, enum stdlib call, struct type_kind_detail_pair_list *stack);
struct detail_option stack_router(const struct plan *p);
struct detail_option stack_entry(const struct plan *p);
// The compiler's `Grapheme { segment: string, index: number }`, which the plan declares when it
// calls `graphemes`.
struct detail_option stack_grapheme(const struct plan *p);
// ---- plan/src/bytes.rs -------------------------------------------------------------------------

// Most rows, strings, or pool bytes one count may announce; a hostile count is refused before
// anything is allocated from it. 64 Mi: a large app's code pool passes 16 MiB, and `count` also
// refuses any count over the bytes left.
enum : size_t { MAX_COUNT = 67108864 };
// Most elements reserved up front from an announced count; a larger count grows the vector as
// elements actually decode, so a short payload cannot make the decoder reserve more than it will
// ever fill.
enum : size_t { RESERVE = 1024 };
// Start at byte 0.
struct bytes_reader bytes_reader_new(struct u8_list bytes);
struct bytes_reader bytes_reader_at(struct u8_list bytes, size_t pos);
// Bytes not yet read.
size_t bytes_reader_remaining(const struct bytes_reader *self);
// How many of `n` announced elements, each at least `each` bytes encoded, to reserve up front:
// what the bytes left could hold, so a short payload reserves no more than it fills and a whole
// one reserves exactly, with no slack from growing.
size_t bytes_reader_reserve(const struct bytes_reader *self, size_t n, size_t each);
// Current offset.
size_t bytes_reader_position(const struct bytes_reader *self);
// Whether everything has been read.
bool bytes_reader_is_empty(const struct bytes_reader *self);
// Take `n` bytes.
bool bytes_reader_bytes(struct bytes_reader *self, size_t n, struct u8_list *out, struct plan_error *error);
// A count that will be allocated from: bounded before it is trusted.
bool bytes_reader_count(struct bytes_reader *self, size_t *out, struct plan_error *error);
// The next byte, not read.
struct u8_option bytes_reader_peek(const struct bytes_reader *self);
// One byte.
bool bytes_reader_u8(struct bytes_reader *self, uint8_t *out, struct plan_error *error);
// Little-endian u16.
bool bytes_reader_u16(struct bytes_reader *self, uint16_t *out, struct plan_error *error);
// Little-endian u32.
bool bytes_reader_u32(struct bytes_reader *self, uint32_t *out, struct plan_error *error);
// Little-endian u64.
bool bytes_reader_u64(struct bytes_reader *self, uint64_t *out, struct plan_error *error);
// Little-endian f64.
bool bytes_reader_f64(struct bytes_reader *self, double *out, struct plan_error *error);
// A length-prefixed UTF-8 string.
bool bytes_reader_string(struct bytes_reader *self, struct slice *out, struct plan_error *error);
// A length-prefixed UTF-8 string, borrowed from the input.
bool bytes_reader_str(struct bytes_reader *self, struct slice *out, struct plan_error *error);
// Continue from `r`.
struct sticky sticky_new(struct bytes_reader r);
// Whether a read has failed.
bool sticky_failed(const struct sticky *self);
// Record `error` unless one came first, and go on with `placeholder`.
bool sticky_fail_bool(struct sticky *self, struct plan_error error, bool placeholder);
// Record `error` unless one came first, and go on with `placeholder`.
double sticky_fail_f64(struct sticky *self, struct plan_error error, double placeholder);
// Record `error` unless one came first, and go on with `placeholder`.
uint16_t sticky_fail_u16(struct sticky *self, struct plan_error error, uint16_t placeholder);
// Record `error` unless one came first, and go on with `placeholder`.
uint32_t sticky_fail_u32(struct sticky *self, struct plan_error error, uint32_t placeholder);
// Record `error` unless one came first, and go on with `placeholder`.
uint8_t sticky_fail_u8(struct sticky *self, struct plan_error error, uint8_t placeholder);
// Record `error` unless one came first, and go on with `placeholder`.
enum activate_policy sticky_fail_activate_policy(struct sticky *self, struct plan_error error, enum activate_policy placeholder);
// Record `error` unless one came first, and go on with `placeholder`.
enum binding_kind sticky_fail_binding_kind(struct sticky *self, struct plan_error error, enum binding_kind placeholder);
// Record `error` unless one came first, and go on with `placeholder`.
enum event_kind sticky_fail_event_kind(struct sticky *self, struct plan_error error, enum event_kind placeholder);
// Record `error` unless one came first, and go on with `placeholder`.
enum generated_mutation_mode sticky_fail_generated_mutation_mode(struct sticky *self, struct plan_error error, enum generated_mutation_mode placeholder);
// Record `error` unless one came first, and go on with `placeholder`.
enum paint_policy sticky_fail_paint_policy(struct sticky *self, struct plan_error error, enum paint_policy placeholder);
// Record `error` unless one came first, and go on with `placeholder`.
enum region_kind sticky_fail_region_kind(struct sticky *self, struct plan_error error, enum region_kind placeholder);
// Record `error` unless one came first, and go on with `placeholder`.
enum render_policy sticky_fail_render_policy(struct sticky *self, struct plan_error error, enum render_policy placeholder);
// Record `error` unless one came first, and go on with `placeholder`.
enum route_param_kind sticky_fail_route_param_kind(struct sticky *self, struct plan_error error, enum route_param_kind placeholder);
// Record `error` unless one came first, and go on with `placeholder`.
enum route_presentation sticky_fail_route_presentation(struct sticky *self, struct plan_error error, enum route_presentation placeholder);
// Record `error` unless one came first, and go on with `placeholder`.
enum stack_member_kind sticky_fail_stack_member_kind(struct sticky *self, struct plan_error error, enum stack_member_kind placeholder);
// Record `error` unless one came first, and go on with `placeholder`.
enum surface_args_mode sticky_fail_surface_args_mode(struct sticky *self, struct plan_error error, enum surface_args_mode placeholder);
// Record `error` unless one came first, and go on with `placeholder`.
enum type_kind sticky_fail_type_kind(struct sticky *self, struct plan_error error, enum type_kind placeholder);
// Record `error` unless one came first, and go on with `placeholder`.
void sticky_fail_unit(struct sticky *self, struct plan_error error);
double sticky_read_f64(struct sticky *self, bool (*read)(void *context, struct bytes_reader *, double *out, struct plan_error *error), void *context);
uint16_t sticky_read_u16(struct sticky *self, bool (*read)(void *context, struct bytes_reader *, uint16_t *out, struct plan_error *error), void *context);
uint32_t sticky_read_u32(struct sticky *self, bool (*read)(void *context, struct bytes_reader *, uint32_t *out, struct plan_error *error), void *context);
uint8_t sticky_read_u8(struct sticky *self, bool (*read)(void *context, struct bytes_reader *, uint8_t *out, struct plan_error *error), void *context);
void sticky_read_unit(struct sticky *self, bool (*read)(void *context, struct bytes_reader *, struct plan_error *error), void *context);
// `Reader::position`.
size_t sticky_position(const struct sticky *self);
// `Reader::reserve`.
size_t sticky_reserve(const struct sticky *self, size_t n, size_t each);
// Take a whole table only when all its rows fit. Otherwise leave the cursor in place for
// field-by-field error reporting.
struct u8_list_option sticky_table(struct sticky *self, size_t n, size_t width);
// Skip complete rows. Leave a partial row for the field decoder.
bool sticky_skip_rows(struct sticky *self, size_t n, size_t width);
// `Reader::u8`.
uint8_t sticky_u8(struct sticky *self);
// `Reader::u16`.
uint16_t sticky_u16(struct sticky *self);
// `Reader::u32`.
uint32_t sticky_u32(struct sticky *self);
// `Reader::f64`.
double sticky_f64(struct sticky *self);
// The reader, or the first error.
bool sticky_finish(struct sticky self, struct bytes_reader *out, struct plan_error *error);
// A writer with `cap` bytes reserved up front.
struct bytes_writer bytes_writer_with_capacity(size_t cap);
void bytes_writer_push_op(struct bytes_writer *self, uint8_t op, struct u8_list tail);
// The bytes.
struct u8_list bytes_writer_into_vec(struct bytes_writer self);
// Bytes written so far.
size_t bytes_writer_len(const struct bytes_writer *self);
// Raw bytes.
void bytes_writer_bytes(struct bytes_writer *self, struct u8_list b);
void bytes_writer_extend_with(struct bytes_writer *self, void (*f)(void *context, struct u8_list *), void *context);
// One byte.
void bytes_writer_u8(struct bytes_writer *self, uint8_t v);
// Little-endian u16.
void bytes_writer_u16(struct bytes_writer *self, uint16_t v);
// Little-endian u32.
void bytes_writer_u32(struct bytes_writer *self, uint32_t v);
// Little-endian u64.
void bytes_writer_u64(struct bytes_writer *self, uint64_t v);
// Little-endian f64.
void bytes_writer_f64(struct bytes_writer *self, double v);
// A length-prefixed UTF-8 string.
void bytes_writer_string(struct bytes_writer *self, struct slice s);
// ---- plan/src/code_links.rs --------------------------------------------------------------------

// Start a generated registry with its owned bytecode policy.
struct slice code_links_header(bool paged);
// This decoder selection also links the optional table into the product's plan type.
#define CODE_LINKS_FIELD_DEFAULTS TEXT(".with_field_defaults()")
// Fixed products only read the date style extension when their plan requires it.
#define CODE_LINKS_DATE_STYLES TEXT("// standalone date styles\n")
// The whole date with its weekday is a form of its own.
#define CODE_LINKS_FULL_DATES TEXT("// full dates\n")
// The units of `formatNumber`'s `"file"`.
#define CODE_LINKS_FILE_SIZES TEXT("// file sizes\n")
// Shared arithmetic in a generated registry or an archive built before its registry.
#define CODE_LINKS_FUNCTIONS TEXT(".with_functions()")
// The kinds of the release's own plan, which bound an update that can bring any expression.
#define CODE_LINKS_KINDS TEXT(".with_kinds(")
// Fixed products only need the row cascade and resolver when a grid declares rows.
#define GRID_ROWS TEXT("// grid row templates\n")
// Fixed products only need the `order` cascade when a box declares one.
#define CODE_LINKS_ITEM_ORDER TEXT("// flex and grid item order\n")
// The host reads the hours that a person chose only for a plan that writes or shows them.
#define CODE_LINKS_FORMAT_HOURS TEXT("// format hours\n")
// The week's first day needs the regions' table and the person's setting.
#define CODE_LINKS_FIRST_DAY TEXT("// first day of the week\n")
// Fixed products only keep a size apart from the style when a text can shrink to its box.
#define TEXT_FIT TEXT("// shrinking text\n")
// Fixed products only carry a text's language when an element declares `lang`.
#define CODE_LINKS_TEXT_LANGUAGE TEXT("// text language\n")
// ---- plan/src/code_pool.rs ---------------------------------------------------------------------

// Read the entire pool without retaining a flat copy or warming the page cache.
struct u8_list plan_code_bytes(const struct plan *self);
// Detach this plan's bytecode for editing. Shared plans keep their pages.
struct u8_list *plan_code_mut(struct plan *self);
// Install a rewritten pool without first decompressing the old one.
void plan_replace_code(struct plan *self, struct u8_list bytes);
// Read one validated range, assembling only bodies that cross pages.
struct u8_list plan_code_at(const struct plan *self, struct plan_code c);
// Logical byte length of the bytecode pool.
size_t plan_code_len(const struct plan *self);
// Whether the bytecode uses compressed pages.
bool plan_is_code_paged(const struct plan *self);
// ---- plan/src/collection.rs --------------------------------------------------------------------

extern const unsigned __int128 BODY_TABLES;
// Encode the origin's one projection, with ascending key order in its original form.
struct u8_list collection_encode_origin_order(uint32_t key, uint32_t field, bool descending);
// The most fields a collection's row holds: every field a `Field` instruction addresses, whose
// index is a u16. The store's catalog holds more (699,040), so this limit binds.
enum : size_t { ROW_FIELDS = 65536 };
bool served_part_is_extended(const struct served_part *self, struct u8_list order);
// Maximum depth of a field pointer, matching the reply reader's container budget.
enum : size_t { FIELD_POINTER_DEPTH = 127 };
// A GraphQL reply can check errors while selecting a separate named root member.
bool collection_served_graphql_pointer(struct slice path);
struct slice_option collection_unescape_pointer_token(struct slice token);
// Unescaped RFC 6901 tokens of a non-empty pointer starting with `/`, or `None` if invalid.
struct slice_list_option collection_parse_field_pointer(struct slice p);
// The first invalid explicit field pointer or conflict, by field place.
struct size_option collection_invalid_field_pointer(const struct plan *plan, uint32_t shape, struct slice_list pointers);
struct collection_error collection_error_from_plan_error(struct plan_error error);
void collection_error_put(struct builder *b, const struct collection_error *self);
static inline struct slice collection_error_text(const struct collection_error *self) {
    struct builder b = {};
    collection_error_put(&b, self);
    return built(&b);
}
// The repeat key of a window over a two-field key, which no two rows share: the first field's
// text with its length and `:` before it, then `:` and the second field's text. The compiler
// emits it and admission compares a window's key with it. `load` pushes part 0 or 1's value and
// answers whether it is text; a part that is not is made text.
bool collection_composite_key_unit(struct asm_ *asm_, struct str_id colon, bool (*load)(void *context, struct asm_ *, size_t, bool *out), void *context);
struct collection_error collection_named(struct slice name, struct collection_refusal reason);
bool collection_plan_equal(const struct collection_plan *self, const struct collection_plan *other);
#if PLAN_ACCOUNT_WORK
struct account_frame_work collection_plan_account_frame_work(const struct collection_plan *self);
#endif
// Validate and encode a plan, retaining the normalized plan and declaration.
bool collection_plan_from_plan(struct plan plan, struct collection_declaration declaration, struct collection_plan_u8_list_pair *out, struct collection_error *error);
// Encode one collection around a running GUI plan.
bool collection_plan_encode(const struct plan *plan, struct collection_declaration_list declarations, struct u8_list *out, struct collection_error *error);
// `CollectionPlan::decode` of any envelope, a served form's included.
bool collection_plan_decode_extended(struct u8_list bytes, enum collection_admission admission, struct collection_plan *out, struct collection_error *error);
// Read any served form without selecting projected origin order.
bool collection_plan_decode_served_extended(struct u8_list bytes, enum collection_admission admission, struct collection_plan *out, struct collection_error *error);
// Decode a collection with the reader and owned code storage selected by its links.
bool collection_plan_decode_product_true_false_true(struct u8_list bytes, enum collection_admission admission, struct collection_plan *out, struct collection_error *error);
// Decode a collection with the reader and owned code storage selected by its links.
bool collection_plan_decode_product_true_true_true(struct u8_list bytes, enum collection_admission admission, struct collection_plan *out, struct collection_error *error);
// Borrow the validated inner plan. The collection region has the ordinary `Each` kind here. Route
// it by the declaration's region ID.
const struct plan *collection_plan_plan(const struct collection_plan *self);
// Borrow the validated declaration.
const struct collection_declaration *collection_plan_declaration(const struct collection_plan *self);
// Partition policy retained by an admitted account envelope.
struct account_partition_option collection_plan_account_partition(const struct collection_plan *self);
// The origin's non-default order, if declared and admitted.
struct u32_bool_pair_option collection_declaration_projected_order(const struct collection_declaration *self);
// Whether this plan takes its window in stored reply order.
bool collection_declaration_is_in_served_order(const struct collection_declaration *self);
bool collection_declaration_validate_false(const struct collection_declaration *self, struct collection_error *error);
bool collection_declaration_validate_true(const struct collection_declaration *self, struct collection_error *error);
bool collection_declaration_check_decoded(const struct collection_declaration *self, const struct plan *plan, struct u8_list wire_code, bool (*sets)(const struct collection_declaration *, const struct plan *, const struct write_site *, uint32_t *, struct collection_error *error), struct collection_error *error);
bool collection_declaration_check_arguments(const struct collection_declaration *self, const struct plan *plan, struct u8_list wire_code, bool (*sets)(const struct collection_declaration *, const struct plan *, const struct write_site *, uint32_t *, struct collection_error *error), struct u32_u32_pair *out, struct collection_error *error);
bool collection_set_check(const struct collection_declaration *arg0, const struct plan *arg1, const struct write_site *arg2, uint32_t *arg3, struct collection_error *error);
bool collection_declaration_set_fields(const struct collection_declaration *self, const struct plan *plan, const struct write_site *site, uint32_t *visits, struct u32_list *out, struct collection_error *error);
struct opcode_u32_option_pair_option collection_instruction(struct bytes_reader *reader, uint32_t *visits);
// A collection row field's scalar kind, and whether it is an option of it: a string, a number or
// a bool, or in a served collection's row an option of one; any other kind is none. The one rule
// the plan's check and the engine that opens the rows apply.
struct type_kind_bool_pair_option collection_row_field(const struct plan *plan, uint32_t ty, bool served);
bool collection_is_bool_slot(const struct plan *plan, uint32_t id, bool initial);
bool collection_is_outcome_slot(const struct plan *plan, uint32_t id);
bool collection_read_sites(struct bytes_reader *reader, struct write_site_list *out, struct plan_error *error);
uint32_t collection_word(struct u8_list row, size_t offset);
// ---- plan/src/collection/account.rs ------------------------------------------------------------

// Seal the account's origin at sign-out.
struct account_partition account_partition_keep_sealed(void);
bool account_partition_validate(struct account_partition self, const struct collection_plan *plan, struct collection_error *error);
// Wrap an origin plan in its selected account policy.
bool collection_plan_from_plan_account(struct plan plan, struct collection_declaration declaration, struct account_partition partition, struct collection_plan_u8_list_pair *out, struct collection_error *error);
// The first host account source reached by a resource or executable send.
struct slice_option plan_account_call(const struct plan *self);
// ---- plan/src/collection/body.rs ---------------------------------------------------------------

bool body_body_read(struct u8_list bytes, struct body_body *out, struct plan_error *error);
struct u8_list_option body_body_row(const struct body_body *self, size_t table, uint32_t id);
bool body_body_check_true_false(const struct body_body *self, const struct collection_declaration *decl, uint8_t expected_kind, size_t *out, struct collection_error *error);
bool body_body_check_true_true(const struct body_body *self, const struct collection_declaration *decl, uint8_t expected_kind, size_t *out, struct collection_error *error);
// ---- plan/src/collection/paging.rs -------------------------------------------------------------

// A cursor supplies a pointer and a query name. Absent, paging follows Link headers.
struct paging paging_new(uint16_t max_pages, struct slice_slice_pair_option cursor);
// The response-root pointer and query parameter for a body cursor.
struct slice_slice_pair_option paging_body_cursor(const struct paging *self);
bool paging_validate(const struct paging *self, const struct plan *plan, const struct collection_declaration *decl, struct collection_error *error);
// A paging parameter name as sent in one query field.
bool paging_query_param_ok(struct slice name);
// Whether the URL already names a query field after form decoding its name.
bool paging_query_collision(struct slice url, struct slice name);
// Wrap a validated served envelope with independently selected paging metadata.
bool collection_plan_from_plan_paged(struct plan plan, struct collection_declaration declaration, const struct paging *paging, struct collection_plan_u8_list_pair *out, struct collection_error *error);
// Open a paged envelope and return its settings beside the validated collection plan.
bool collection_plan_decode_paged(struct u8_list bytes, enum collection_admission admission, struct collection_plan_paging_pair *out, struct collection_error *error);
// ---- plan/src/components.rs --------------------------------------------------------------------

struct region_map region_map_new(size_t regions, size_t expected);
void region_map_insert(struct region_map *self, uint32_t k, uint32_t v);
struct region_map region_map_finish(struct region_map self);
struct u32_option region_map_get(const struct region_map *self, uint32_t key);
// Whether `region` is a synthetic arm carrier for a component def or a component use's slot fill
// (`LLP 1243.002` D1).
bool plan_is_component_region(const struct plan *self, uint32_t region);
// Mark every synthetic region once for a pass over a validated plan.
struct bool_list plan_component_regions(const struct plan *self);
// Identify definition arms separately from other arms in a carrier region.
struct bool_list plan_component_bodies(const struct plan *self);
// Resolve declaration parents for a batch of nodes in this validated plan. Definitions can share
// an arm. Use the first definition even when it has no calls, and the first call to that
// definition in plan order.
struct u32_option plan_layout_parents(const struct plan *self, const struct nodes_row *arg1);
// Resolve a single declaration without allocating a batch index.
struct u32_option plan_layout_parent(const struct plan *self, const struct nodes_row *node);
// If `action` is an action-prop placeholder of a framed component def, return `(def, index)`.
struct u32_u32_pair_option plan_component_action_prop(const struct plan *self, uint32_t action);
// Arms that enclose a component timer, through nested calls and slot fills. Each row on these
// paths contributes its position to the mount order.
struct u32_set plan_timed_arms(const struct plan *self);
// Timer rows before the first component range belong to the root.
size_t plan_root_timers(const struct plan *self);
// Whether pointer events have `characterRange`: only an app that reads the field has it.
bool plan_names_character(const struct plan *self);
// Whether pointer events have `isPrimary`: only an app that reads the field has it.
bool plan_names_primary(const struct plan *self);
// Whether one of these handlers supplies a trailing record to a selected action.
bool plan_takes_record(const struct plan *self, struct handlers_row_ref_list handlers, uint32_t scalars, bool (*selected)(void *context, uint32_t), void *context);
// Look up the `ComponentDefFramesRow` for `def`, if `def` is framed.
const struct component_def_frames_row *plan_def_frame(const struct plan *self, uint32_t def);
// Look up the `ComponentUseFramesRow` for `use_id`, if any.
const struct component_use_frames_row *plan_use_frame(const struct plan *self, uint32_t use_id);
// If `derive` is a value-prop placeholder of a compiled component def, return `(def, index)`.
struct u32_u32_pair_option plan_component_prop(const struct plan *self, uint32_t derive);
bool plan_walk_slot_ancestors_u32(const struct plan *self, struct u32_option node, struct u32_option arm, const struct region_map *slot_region_to_use, struct u32_list *visited_slot_regions, bool (*on_region)(void *context, uint32_t, struct u32_option *out), void *context, struct u32_option *out);
bool plan_walk_slot_ancestors_unit(const struct plan *self, struct u32_option node, struct u32_option arm, const struct region_map *slot_region_to_use, struct u32_list *visited_slot_regions, bool (*on_region)(void *context, uint32_t, bool *out), void *context, bool *out);
bool plan_validate_components(const struct plan *self, struct plan_error *error);
// ---- plan/src/defaults.rs ----------------------------------------------------------------------

// Products without the extension carry no table or decoder.
struct field_defaults_row_list plan_declared_defaults(const struct plan *self);
// The declaration attached to a record field, in the sparse table.
const struct field_defaults_row *plan_default_for(const struct plan *self, uint32_t field);
// Resolve a declaration against its field type, including optionality.
struct plan_value_option plan_default_value(const struct plan *self, const struct field_defaults_row *row);
bool plan_validate_field_defaults(const struct plan *self, struct plan_error *error);
// ---- plan/src/dials.rs -------------------------------------------------------------------------

// Whether the design has a dial that changes while the app runs.
bool plan_has_dials(const struct plan *self);
// The default of dial `name`.
struct f64_option plan_dial_default(const struct plan *self, struct slice name);
// ---- plan/src/entry.rs -------------------------------------------------------------------------

// An entry kind that is safe as a bundle filename on every host.
bool entry_identifier(struct slice value);
// ---- plan/src/family_name.rs -------------------------------------------------------------------

// Whether `member`, one unquoted member of a `font-family` list, is a family name as CSS parses
// it (CSS Fonts 4 §2.1 `<custom-ident>+`): CSS identifiers separated by whitespace. A lone
// identifier may not be a CSS-wide keyword or `default`, and a complete generic family may not
// begin a longer name. Chrome, Firefox and WebKit agree on each case
// (`CSS.supports("font-family", …)`, 2026-10-12); compiled literals and run-time strings are
// checked by this one rule.
bool family_name_is_css_family_name(struct slice member);
// ---- plan/src/fetch_body.rs --------------------------------------------------------------------

// Whether a JSON body carries parameter `name` of `row`. One that only a header names, such as a
// login token, is sent in that header alone.
bool plan_fetch_body_carries(const struct plan *self, const struct fetches_row *row, struct slice name);
// ---- plan/src/functions.rs ---------------------------------------------------------------------

// Visit all code, including arithmetic interpreted directly by the call handler.
void plan_each_code(const struct plan *self, void (*f)(void *context, struct plan_code), void *context);
// A function body is arithmetic over its own arguments: numbers, argument loads and the number
// operators, ending in one `Return`. It makes no call, jump or callback, so a call costs what the
// expression it replaces costs, and no host needs more than the opcodes it lists.
bool plan_validate_functions_in(const struct plan *self, struct u8_list *code, struct plan_error *error);
// ---- plan/src/i18n.rs --------------------------------------------------------------------------

// CLDR's plural categories.
extern const struct slice_list PLURAL_CATEGORIES;
// Compile a catalog entry: a text accepted by `validate_message`, or
//
// ```text
// .input {$name :number} .match $name <key> {{<text>}} … * {{<text>}}
// ```
//
// Without `.input` the message chooses by the printed value. Any white space separates the parts.
bool i18n_compile_message(struct slice text, struct i18n_message *out, struct slice *error);
// Where the `}}` of an arm's text starts, past escapes and placeholders.
struct size_option i18n_closing(struct slice text);
// The arguments the message reads: the one that chooses first, then the placeholders of every
// text.
struct slice_list i18n_message_placeholders(const struct i18n_message *self);
// ---- plan/src/input.rs -------------------------------------------------------------------------

// Keep the validation proof unless a portable page needs a host binding.
bool plan_input_for_page_target(struct plan_input self, struct slice target, struct plan_input *out, struct slice *error);
// Borrow the shared allocation. A copy-on-write edit detaches the caller.
struct plan *plan_input_plan(const struct plan_input *self);
// Lend the plan and its validation guarantee together.
struct plan_view plan_input_view(const struct plan_input *self);
struct plan *plan_input_into_plan(struct plan_input self);
struct plan_input plan_input_into_input(struct plan_input self);
// The fixed text session admits only font and type metadata, the leaf and its binding.
extern const unsigned __int128 TEXT_ROOT_TABLES;
unsigned __int128 tables_base(bool components, bool paginated);
// Table IDs the wire reader may admit for this product.
unsigned __int128 tables_mask(struct tables self);
// Choose a specialized entry so unused tables have no validation code.
//
// Call it in a constant, and mark every function that calls it `#[inline]`. A build then compiles
// only the entry a product chose; otherwise it compiles all of them, one for each combination of
// the table groups.
bool tables_validator(struct tables self, struct plan_view arg1, bool arg2, const struct plan **out, struct plan_error *error);
// ---- plan/src/launch_set.rs --------------------------------------------------------------------

// The most rows a set holds: a plan that would derive more derives none.
enum : size_t { LAUNCH_ROWS = 8 };
// The name of `f`'s source.
struct slice launch_set_reads_source(struct launch_set_reads *self, const struct fetches_row *f);
// The name of token `t`.
struct str_id launch_set_reads_token(struct launch_set_reads *self, const struct theme_row *t);
// The index of the plan `reads` reads.
struct launch_set_index launch_set_index_new(struct launch_set_reads *reads);
const struct fetches_row *launch_set_index_source(struct launch_set_index *self, struct launch_set_reads *arg1, struct slice name);
bool launch_set_index_token(struct launch_set_index *self, struct launch_set_reads *arg1, struct str_id s);
// The launch set of `plan`, in one pass over its resources.
struct launch_set_slice launch_set_slice_derive(const struct plan *plan);
// A root resource's arguments as what the launch URL decides, beside its gate, within the
// resource's allowance: so a fork per branch stays linear in its code, and a local read twice per
// application cannot double its term past 256 nodes. The row copies its source's `headers`, so
// their text is charged as its terms' is. The gate is moved into the row, and left in place when
// the resource is refused.
bool launch_set_read(const struct resources_row *r, struct launch_set_launch_slice_result *gate, struct slice_slice_pair_list headers, struct scratch *scratch, struct launch_set_reads_mut_launch_set_index_mut_pair arg4, struct launch_set_launch_launch_set_launch_list_pair *out, struct slice *error);
// What the launch URL decides of `code`.
bool launch_set_decided(struct plan_code code, struct scratch *scratch, struct launch_set_reads_mut_launch_set_index_mut_pair at, struct launch_set_launch *out, struct slice *error);
// The value of `code` from `pc`, given its stack and locals, each local beside whether it was
// read; a branch on what the launch URL decides reads both ways. Anything else refuses, named.
bool launch_set_body(struct plan_code code, size_t pc, size_t stack_base, size_t locals_base, struct scratch *scratch, struct launch_set_reads_mut_launch_set_index_mut_pair arg5, struct abs *out, struct slice *error);
// Why a resource whose gate, arguments and headers hold more than 4,096 bytes of text derives no
// row.
#define LAUNCH_SET_LONG TEXT("a literal too long to read at launch")
// Counts `n` instructions read, term nodes built and bytes of text charged, refusing the resource
// past its 1,024, 256 or 4,096: each compared on the resource's own count, so a running count
// that saturates cannot pass one.
bool launch_set_reads_spend(struct launch_set_reads *self, struct u32_x3 n, struct slice *error);
// The nodes of the terms `a` holds, and the bytes of their text: a string literal's or a query
// parameter's name.
struct u32_x2 launch_set_nodes(struct abs_ref_list a);
// The kind of value `t` is, when every way it reads gives one: number, boolean or string.
struct u8_option launch_set_kind(const struct launch_set_launch *t);
// Strictly verify that a GraphQL document contains at least one read-only `query` operation (or
// shorthand `{ ... }`) and ZERO top-level `mutation` or `subscription` definitions anywhere in
// the document (`LLP 1240.002` D2). `#![no_std]`-clean.
bool launch_set_is_readonly_graphql_document(struct slice doc);
// ---- plan/src/lib.rs ---------------------------------------------------------------------------

// Whether the product prints `formatDate`'s `"full"`, the last of `DATE_STYLES`.
#define PLAN_FULL_DATES true
// Whether the product prints `formatNumber`'s `"file"`.
#define PLAN_FILE_SIZES true
// Static routes store this sentinel in `routes.pages` (LLP 1235 D2). `routes.pages_args` holds a
// `Value::List` of strings. Authored identifiers exclude `@`.
#define STATIC_PAGES TEXT("@static")
// Begins the command that follows a reveal with `then=`. The action's name completes it, and the
// held values are its arguments (LLP 1070.000 §1).
#define REVEAL_THEN TEXT("@then/")
// Begins the command that follows a `setSelectionRange` with `then=` (LLP 1258.001 D3.3).
#define SELECTION_THEN TEXT("@selected/")
// Begins the command of `motion("id", then=action)`. The action's name completes it. Its
// arguments are the element's `id` and then the held values (LLP 1172.012 E13).
#define MOTION_THEN TEXT("@moved/")
// The action that takes the result of `command`, if it names one with `then=`.
struct slice_option plan_command_result(struct slice command);
// The type of a range that a field's selection hands an action (LLP 1258.001 D3.2).
#define TEXT_RANGE TEXT("TextRange")
// The field of a `TEXT_RANGE` that names the text it belongs to. Authored names exclude `@`.
#define TEXT_RANGE_TEXT TEXT("@text")
// The send that replaces a range only while the field still holds that text.
#define COMMIT_TEXT_RANGE TEXT("commitTextRange")
// The source of `send outcome = share(url=link)` (LLP 1069.003). An app can have a source of its
// own named `share`, and authored names exclude `@`.
#define SHARE_SEND TEXT("@share")
// Commands drained together after a successful turn (LLP 1096).
extern const struct slice_list SOUND_COMMANDS;
// Prefix of the trailing argument that identifies a declared view event.
#define EVENT_MARKER TEXT("exact:event:")
// ActivityKit's ordered placement identities (LLP 1126.001 WP8).
extern const struct slice_list ACTIVITY_PLACEMENTS;
// `haptic(kind)`'s kinds, a sequence step's too (LLP 1077 D14): the presses `-exact-press-haptic`
// takes (`PressHaptic` in the kernel's schema), `impact` (`impact-medium`'s), and the outcomes,
// which an action plays and a press does not, since at touch-down nothing has succeeded yet.
extern const struct slice_list HAPTIC_KINDS;
struct jump_checks jump_checks_default(void);
// The path's string id, for `exact_core_plan::icons::icon_of` to hand
// `exact_schema::Icon::of_row`, the one reader of the marker. Call it nowhere else.
struct str_id icon_path_id_raw_for_icon(struct icon_path_id self);
// The declared list maximum, when the type has one.
struct u32_option plan_list_maximum(const struct plan *self, uint32_t ty);
// The declared maximum exceeded by a list with this length.
struct u32_option plan_list_length_violation(const struct plan *self, uint32_t ty, size_t length);
// The continuation and identity of a paginated resource (LLP 1262).
const struct resource_pages_row *plan_pagination(const struct plan *self, uint32_t resource);
bool plan_validate_resource_pages_in(const struct plan *self, struct u8_list *code, struct plan_error *error);
bool plan_validate_base_semantics_in(const struct plan *self, struct u8_list *code, struct plan_error *error);
// Every node and region sits at most `MAX_SITE_DEPTH` levels below the root, following node
// parents and arm regions (no recursion here). A site with a parent is in its parent's arm, so a
// walk out through arms (`frame_cut`) follows these same edges and ends too.
bool plan_validate_site_depth(const struct plan *self, struct plan_error *error);
// Whether a slot of type `ty` may be persisted (LLP 1116 D5): no part of it is `unit`. The type
// table may still hold a cycle here, so each type is read once.
bool plan_persistable(const struct plan *self, uint32_t ty);
// Validate the slot relation a mutation assignment relies on at runtime.
bool plan_validate_mutation_slot(const struct plan *self, uint32_t mutation, struct plan_error *error);
// Whether a plan asset source is a portable local relative path.
//
// Paths use `/`-separated non-empty segments. Schemes, authorities, roots, queries, fragments,
// parent/current traversal, URL escapes, backslashes, and control characters are refused before
// any host resolves the source.
bool plan_is_portable_asset_path(struct slice source);
// The bit a platform holds in a `hatches` row's mask (LLP 1075.003.000.001 §4.3), in the order
// the manifest's names are listed.
uint16_t plan_hatch_platform_bit(struct slice platform);
// Declare a hatch word and the platforms that handle it, after lowering: the row comes from
// `app.json`, not from Contract.
void plan_add_hatch(struct plan *self, struct slice word, uint16_t platforms);
// The wire name of a declared package event.
struct slice_option plan_view_event_name(const struct plan *self, const struct handlers_row *handler);
// Split a package event's trailing wire name from its bound arguments.
struct slice_args_range_pair_option plan_view_event(const struct plan *self, const struct handlers_row *handler);
// Declare a package's view, after lowering: the row comes from the package's `exact.json`, not
// from Contract (LLP 1133.001 D1).
void plan_add_view(struct plan *self, struct slice tag, struct slice_slice_pair interface, bool displayed, struct slice_list binds, struct slice agent);
// Replace module row `i`'s declared substitute, after lowering: the bake adds what `app.json`
// says the platform would show (LLP 1133.023 §10).
void plan_set_module_substitute(struct plan *self, size_t i, struct slice json);
// Set tool row `i`'s face, the manifest's `intents` face for it as a JSON object (LLP 1133.023
// D8), after lowering.
void plan_set_tool_face(struct plan *self, size_t i, struct slice json);
struct str_id plan_intern(struct plan *self, struct slice text);
bool plan_visit_resource(const struct plan *self, const struct resources_row *row);
// A resource over a list's list and key codes (LLP 1017.000 P4c); `None` for a resource of one
// request.
struct plan_code_plan_code_pair_option plan_resource_each(const struct plan *self, const struct resources_row *r);
// A serving-origin grant resolves only in the HTTP(S) document that owns the source.
#define PLAN_SERVING_ORIGIN TEXT("serving")
// A host without a serving origin cannot dispatch a root-relative source.
#define PLAN_MISSING_SERVING_ORIGIN TEXT("This source needs a serving HTTP(S) origin. Serve the publication over HTTP(S) or declare an absolute source URL for this host.")
// The declared row of source `name`, when the runner answers it with one HTTP request (LLP
// 1162.001).
const struct fetches_row *plan_fetch_named(const struct plan *self, struct slice name);
// Where to look after `reason` on HTTP failure: a top-level member, or a JSON Pointer when it
// starts with `/`.
struct slice_option plan_refusal_field(const struct plan *self, uint32_t source);
bool plan_validate_refusals(const struct plan *self, struct plan_error *error);
// A declared source's parts in `range`, each as `(name, value)`.
struct slice_slice_pair_list plan_fetch_parts(const struct plan *self, struct fetch_parts_range range);
// The action that takes the result of a command (`command_result`).
struct u32_option plan_result_action(const struct plan *self, struct slice command);
// Every action that the `then=` of a command can run, once.
struct u32_list plan_result_actions(const struct plan *self);
// The native module row of source `name`, when a module answers it rather than the app's data
// (LLP 1133.002 D13).
const struct modules_row *plan_module_named(const struct plan *self, struct slice name);
// Root resource indices read transitively by `row.predicate` (`LLP 1212.001` D2), encoded as
// comma-separated decimal `u32` indices (`""` when synchronous).
struct u32_list plan_route_guard_resources(const struct plan *self, const struct route_guards_row *row);
// Iterate a guard's resource indices without materializing the list.
struct u32_list plan_route_guard_resource_ids(const struct plan *self, const struct route_guards_row *row);
// The synthesized `@route_hold` root bool slot, if any route guard is resource-backed (`LLP
// 1212.001` D2).
struct u32_option plan_route_hold_slot(const struct plan *self);
// Statically enumerated parameter values for a `render=build pages=...` route (`LLP 1235` D2).
//
// Returns `Some(values)` (possibly empty for `pages=[]`) when `route.pages == STATIC_PAGES`, or
// `None` for open routes and external `pages=source(...)` declarations.
struct slice_list_option plan_route_static_pages(const struct plan *self, const struct routes_row *route);
// ---- plan/src/lives.rs -------------------------------------------------------------------------

// Whether any source is `live`.
bool plan_has_live_sources(const struct plan *self);
// Whether source `source` is `live`.
bool plan_is_live(const struct plan *self, uint32_t source);
bool plan_validate_lives(const struct plan *self, struct plan_error *error);
// ---- plan/src/looks.rs -------------------------------------------------------------------------

// The state that it holds in: 1 `:hover`, 2 `:focus-visible`, 3 `:active`.
uint8_t looks_row_held(const struct looks_row *self);
// How many elements above `node` the one in that state is; 0 for `node` itself.
uint8_t looks_row_up(const struct looks_row *self);
// An element's own `:active` lowers to its press paint, so only a named child has a look of state
// 3.
bool looks_row_has_state(const struct looks_row *self);
// The same for one look at a time.
struct u32_option plan_look_owner(const struct plan *self, const struct looks_row *arg1);
// ---- plan/src/mismatch.rs ----------------------------------------------------------------------

// Where a value that does not conform to `ty` first differs from it: a path from the value's root
// and what was there, the refusal's `why` (LLP 1101.002 §0 P9). Only asked once a value is
// refused.
struct slice mismatch(const struct plan *plan, const struct plan_value *value, uint32_t ty);
struct slice_option mismatch_differs(const struct plan *plan, const struct plan_value *value, uint32_t ty, struct builder *path);
// A value as a refusal names it. It can reach a log, so no string's text is in it.
struct slice mismatch_found(const struct plan_value *value);
// ---- plan/src/mutation_failures.rs -------------------------------------------------------------

// Mark a local failure read before it becomes an ordinary slot load. A boolean `failed` test
// alone needs no HTTP body decoder.
void plan_builder_read_failure_payload(struct plan_builder *self, uint32_t id, uint32_t slot);
// Whether a repeated mutation has a reader of its failure record.
bool plan_reads_local_failure(const struct plan *self);
// Repeated declarations reserve the next two local slots for their status.
struct u32_x2_option plan_mutation_status(const struct plan *self, size_t index);
// Check the local status slots before admitting a repeated owner. Reject cycles in decoded arm
// chains before following them at run time.
bool plan_valid_mutation_owner(const struct plan *self, size_t index, struct u32_option owner);
// Text fields in the value published by resource and mutation failures.
extern const struct slice_list PLAN_FAILURE_FIELDS;
// Whether the declared type matches every field of the built-in failure record.
bool plan_is_failure_record(const struct plan *self, uint32_t id);
// The scalar type shared by sends, pending reads and the optional failure parameter.
struct u32_option plan_send_key_type(const struct plan *self, uint32_t mutation);
bool plan_validate_send_keys_in(const struct plan *self, struct u8_list *code, struct plan_error *error);
// The private action for an accepted failure (LLP 1172.013 E11).
struct u32_option plan_failure_action(const struct plan *self, size_t index);
// Whether an action receives a failure. A plan can name only actions that take replies.
bool plan_handles_failures(const struct plan *self);
// Whether each reply runs `then` with that reply. It must for a `parallel` mutation, whose slot
// can skip one.
bool plan_receives_replies(const struct plan *self, size_t index);
bool plan_validate_mutation_failures(const struct plan *self, struct plan_error *error);
// ---- plan/src/orientation.rs -------------------------------------------------------------------

// Every word the `orientationlock` attribute takes.
extern const struct slice_list ORIENTATION_WORDS;
// All four orientations (`any`).
enum : uint8_t { ORIENTATION_ALL = 15 };
// The orientation bitmask a word names; `None` for `natural`, `current`, `none`, or unknown.
struct u8_option orientation_types(struct slice word);
// ---- plan/src/page.rs --------------------------------------------------------------------------

// The platform names in hatch mask order.
extern const struct slice_list PLATFORMS;
// The product host, including on targets built without the standard library.
extern const struct slice HOST_PLATFORM;
// The publication target shared by all page projections.
struct slice_option plan_page_platform(const struct plan *self);
// Reject a plan published for a different host. Portable plans have no binding.
bool plan_check_page_target(const struct plan *self, struct slice target, struct slice *error);
bool plan_needs_page_target(const struct plan *self);
// Bind a portable page or refuse a publication for another host.
bool plan_bind_page_target(struct plan *self, struct slice target, struct slice *error);
bool plan_validate_page_target(const struct plan *self, struct plan_error *error);
// Keep a stale bake's other fields and an authored stand-in's entire value.
struct plan_value plan_page_default(const struct plan *self, const struct resources_row *row, struct plan_value value, bool baked);
// Reserved resource source, answered before the app data seam.
#define PAGE_SOURCE TEXT("exactPage")
// Compiler-only page projection for shortcut labels.
#define KEYBOARD TEXT("#keyboard")
// Fields an app may declare, filled by name.
extern const struct slice_list PAGE_FIELDS;
// `navigationType`'s words, by their wire code (bits 5–6): the web's
// `PerformanceNavigationTiming.type`, or none where the app is no page a browser loaded (a native
// app's launch).
extern const struct slice_list NAVIGATION_TYPES;
struct page_page page_page_default(void);
// `"visible"` or `"hidden"`, the web's words.
struct slice page_page_visibility_state(struct page_page self);
// Fill a declared field; unknown names are refused.
struct plan_value_option page_page_field(struct page_page self, struct slice name);
// ---- plan/src/refusal.rs -----------------------------------------------------------------------

// How deeply sites may nest: nodes inside nodes and region arms.
enum : size_t { MAX_SITE_DEPTH = 256 };
// Attach the row this code belongs to.
struct plan_error code_error_at(struct code_error self, struct slice table, uint32_t row, struct slice field);
void plan_error_put(struct builder *b, const struct plan_error *self);
static inline struct slice plan_error_text(const struct plan_error *self) {
    struct builder b = {};
    plan_error_put(&b, self);
    return built(&b);
}
// ---- plan/src/schema.rs ------------------------------------------------------------------------

// No type reaches itself through an element or a field.
bool plan_validate_acyclic_types(const struct plan *self, struct plan_error *error);
// ---- plan/src/sheets.rs ------------------------------------------------------------------------

// Whether a scroll toward the top should expand the sheet first.
struct bool_option route_sheet_options_row_scroll_expands(const struct route_sheet_options_row *self);
// Whether an edge-attached sheet follows the controller’s preferred width.
struct bool_option route_sheet_options_row_width_follows(const struct route_sheet_options_row *self);
struct bool_option route_sheet_options_row_preference(uint8_t value);
// A compiler-owned viewport record. Its sole field names a zero-based split row.
#define PLAN_SPLIT_READ TEXT("@splitCollapsed")
// A compiler-owned Boolean slot, true while the person has the pane of a split hidden. The rest
// of its name is the zero-based split row.
#define PLAN_PANE_HIDDEN TEXT("@paneHidden:")
// The row and the slot of every split, in an app that names a pane in one of the three calls.
struct size_u32_pair_list plan_pane_slots(const struct plan *self);
// Guidance for targets without a split reader.
#define PLAN_SPLIT_REMEDY TEXT("This host cannot read splitCollapsed. Use empty= for the initial detail or a host bridge for the split state.")
// The authored order is stable even when the host sorts the stops by height.
struct slice_list plan_sheet_stops(const struct plan *self, const struct routes_row *route);
// Only an unambiguous request can select a stop.
struct size_option plan_sheet_stop(const struct plan *self, const struct routes_row *route, struct slice word);
// Presentations and their optional widths in route order.
struct u32_bool_f64_option_triple_list plan_sheet_sizes(const struct plan *self);
bool plan_validate_sheet_routes(const struct plan *self, struct plan_error *error);
// ---- plan/src/sources.rs -----------------------------------------------------------------------

// Sources answered by the runner, with a result shape selected by each reader.
extern const struct slice_list RUNNER_OWNED_SOURCES;
// Whether this is the built-in `TextRange`. An app's own type of that name has no such field.
bool plan_is_text_range(const struct plan *self, uint32_t id);
// Whether the source is supplied by the host's account subsystem.
bool sources_is_account_source(struct slice name);
// Whether the runner answers `name` (`RUNNER_OWNED_SOURCES`).
bool sources_runner_owned_source(struct slice name);
// Whether a host supplies this source outside the app's data module.
bool sources_host_owned_source(struct slice name);
// The public fields a host may project from `exactAccount()`.
struct type_kind_option sources_account_field(struct slice name);
// ---- plan/src/strings.rs -----------------------------------------------------------------------

// Validate the admitted MF2 simple-message subset before a table is baked. `{name}` is the
// Contract shorthand for MF2's `{$name}`.
bool strings_validate_message(struct slice text, struct slice *error);
// Variable names in a validated message, in order, excluding escaped braces.
struct slice_list strings_placeholders(struct slice text);
// Fill a validated message, refusing malformed syntax and an expansion longer than `limit` bytes
// before allocating it. Unfilled variables keep their spelling.
struct slice_option strings_fill(struct slice text, struct slice_option (*value)(void *context, struct slice), void *context, size_t limit);
bool strings_is_name(struct slice name);
struct strings_piece_slice_result_list strings_pieces(struct slice text);
// The first day of the week where `tag` is from: 1 for Monday to 7 for Sunday, as
// `Temporal.PlainDate`'s `dayOfWeek` counts. The extension `-u-fw-mon` names a person's own.
uint8_t strings_first_day_of_week(struct slice tag);
// The regional format `tag` with a person's first day of the week, 1 to 7, where the region
// starts on another: `en-US-u-fw-mon`.
struct slice strings_with_first_day(struct slice tag, uint8_t day);
// Literal and computed `setLocale` arguments share this bound and tag shape. The empty string
// restores the host language.
bool strings_valid_preference(struct slice tag);
// `language(-subtag)*`, the shape of a language that an app declares (LLP 1027.000.000).
bool strings_is_language_tag(struct slice tag);
// The format locale (LLP 1054.000.003 D6): the resolved table's whole name, then, apart by a
// space no tag holds, the hour cycle the viewer's regional format forces (`exactTime()`'s
// `formatLocale`, `en-US-u-hc-h23`), unless the table's own name forces one: `de h23`,
// `de-u-ca-gregory`.
struct slice strings_format_tag(struct slice table, struct slice format_locale);
// Whether an action can choose the language with `setLocale`. The host keeps such a choice.
bool plan_chooses_locale(const struct plan *self);
// Try every subtag prefix of each preferred language before moving to the next. A match for the
// base language also ends the search.
struct str_id_option plan_resolve_languages(const struct plan *self, struct slice_list languages);
// The writing direction of the table named `locale`, which the document is laid out in: `ltr` or
// `rtl`. An app without tables is laid out from left to right.
struct slice plan_direction_in(const struct plan *self, struct slice locale);
// `key`'s text in the table named `locale`, or in the base when that table lacks it (a
// translation that is behind is still readable).
struct slice_option plan_localized(const struct plan *self, struct slice locale, struct slice key);
// The format data of the table a format locale names (`format_tag`'s `de h23`), and the hour
// cycle it forces, `h12` or `h23`: the one after the space, else the table name's own (LLP
// 1054.000.003 D6). `None` for a table the plan does not have or that carries no data.
struct slice_slice_option_pair_option plan_format_data(const struct plan *self, struct slice locale);
// Strings and their slot come together; each table is sorted by key (lookup is a binary search)
// and named once.
bool plan_validate_texts(const struct plan *self, struct plan_error *error);
// The maximum UTF-8 byte length of a string built by an expression.
enum : size_t { MAX_STRING = 67108864 };
// ---- plan/src/surface_arguments.rs -------------------------------------------------------------

// What begins every record.
extern const struct u8_list SURFACE_ARGUMENTS_MARKER;
// ---- plan/src/timeouts.rs ----------------------------------------------------------------------

// Whether any source limits its requests.
bool plan_has_timeouts(const struct plan *self);
// The most milliseconds one request of `source` may take.
struct u32_option plan_request_timeout(const struct plan *self, uint32_t source);
// `Self::request_timeout` of the source with this name.
struct u32_option plan_timeout_named(const struct plan *self, struct slice source);
bool plan_validate_timeouts(const struct plan *self, struct plan_error *error);
// End a request of this HTTP source that has no whole answer after `ms`.
void plan_builder_timeout(struct plan_builder *self, uint32_t source, uint32_t ms);
// ---- plan/src/timers.rs ------------------------------------------------------------------------

// Computed delays are sparse and sorted by the owning timer's plan index.
struct plan_code_option plan_delay_for_timer(const struct plan *self, uint32_t timer);
bool plan_validate_timers(const struct plan *self, struct plan_error *error);
// ---- plan/src/unsettled.rs ---------------------------------------------------------------------

// The body and owner behind an at-read derive load; settled loads stay values. Static readers use
// this accessor before interpreting a load as an opaque value.
const struct derives_row *plan_unsettled_body(const struct plan *self, uint32_t index);
// Follow a body consisting of one at-read load. Shape readers receive the resolved body and its
// owner; inner loads remain explicit.
struct u8_list_u32_option_option_pair plan_read_code(const struct plan *self, struct u8_list code);
// Follow a body consisting of one at-read load without materializing a paged pool.
struct u8_list_u32_option_option_pair plan_read_code_at(const struct plan *self, struct plan_code code);
// Frames removed when a reader calls a row owned by an enclosing arm. `None` means that owner is
// outside the reader's lexical scope.
struct u32_option plan_frame_cut(const struct plan *self, struct u32_option reader, struct u32_option owner);
bool plan_validate_unsettled_in(const struct plan *self, struct u8_list *code, struct plan_error *error);
// Whether the body only pushes its own literals. Two such bodies push equal values when their
// bytes are equal, because a plan holds each string once.
bool unsettled_is_own_literal(struct u8_list code);
// Whether the body only pushes literals, including through at-read derives (LLP 1035.002 D5).
// Truncated operands and unknown opcodes fail this check.
bool unsettled_is_literal(const struct plan *plan, struct u8_list code);
// ---- plan/src/value.rs -------------------------------------------------------------------------

bool plan_value_equal(const struct plan_value *self, const struct plan_value *other);
// `Unit` — the value of a statement body.
struct plan_value plan_value_default(void);
// A string value: inline when it fits, else shared.
struct plan_value plan_value_str(struct slice s);
// The text, for an arm that matched `str_value!()`; empty for any other value.
struct slice plan_value_text(const struct plan_value *self);
// The text's length in bytes, read without checking it is UTF-8 (it is by construction); 0 for
// any other value.
size_t plan_value_text_len(const struct plan_value *self);
// Whether the value is text.
bool plan_value_is_str(const struct plan_value *self);
// The text as shared text: the value's own allocation, or a new one for inline text. For a caller
// that keeps text beyond the value.
struct slice_option plan_value_to_shared_str(const struct plan_value *self);
// Whether two texts are the same object: one allocation, or equal inline bytes (equal text,
// indistinguishable). `false` when either is not text.
bool plan_value_same_str(const struct plan_value *a, const struct plan_value *b);
// `some(v)`.
struct plan_value plan_value_some(struct plan_value v);
// `none`.
extern const struct plan_value PLAN_VALUE_NONE;
// A record from its fields in order.
struct plan_value plan_value_record(struct plan_value_list fields);
// A list.
struct plan_value plan_value_list(struct plan_value_list items);
// The number, if it is one.
struct f64_option plan_value_as_number(const struct plan_value *self);
// The text, if it is one: the one way text is read (both variants).
struct slice_option plan_value_as_str(const struct plan_value *self);
// The boolean, if it is one.
struct bool_option plan_value_as_bool(const struct plan_value *self);
// Check a value against its plan type at a data seam or in compiled data. Numbers must be finite.
bool plan_value_conforms(const struct plan_value *self, const struct plan *plan, uint32_t ty);
// Check a compiler-supplied argument or captured prop against its plan type. Infinities and NaN
// are allowed.
bool plan_value_typed(const struct plan_value *self, const struct plan *plan, uint32_t ty);
// Canonical encoding into `w`: a tag byte then the payload.
void plan_value_encode(const struct plan_value *self, struct bytes_writer *w);
void plan_value_encode_into(const struct plan_value *self, struct u8_list *buf);
// The canonical bytes.
struct u8_list plan_value_to_bytes(const struct plan_value *self);
// Decode exactly one value from `bytes`. Trailing bytes are a refusal.
bool plan_value_from_bytes(struct u8_list bytes, struct plan_value *out, struct plan_error *error);
// Decode within the remaining node and UTF-8 byte budgets. Exhaustion returns `Ok(None)` so a
// caller can distinguish it from malformed input.
bool plan_value_from_bytes_bounded(struct u8_list bytes, struct u64_size_pair arg1, struct plan_value_option *out, struct plan_error *error);
bool plan_value_unbounded(uint64_t arg0, size_t arg1, struct plan_error *error);
// One FxHash step.
uint64_t value_mix(uint64_t h, uint64_t x);
// Longest string shared, in bytes.
enum : size_t { VALUE_STRINGS_SHORT = 24 };
enum : size_t { VALUE_STRINGS_SLOTS = 4096 };
// Strings a value decodes before it gets a table.
enum : uint32_t { VALUE_STRINGS_AFTER = 64 };
struct slice value_strings_get(struct value_strings *self, struct slice s, size_t remaining);
enum : size_t { OBJECTS_SLOTS = 8192 };
// Objects a value decodes before it gets a table.
enum : uint32_t { OBJECTS_AFTER = 64 };
// Longest object shared: a long list is rarely repeated whole, and each of its items would cost a
// hash.
enum : size_t { OBJECTS_LONGEST = 32 };
bool objects_sharing(struct objects *self);
// The object of `stack[start..]`, which it takes off the stack.
struct plan_value_list objects_get(struct objects *self, bool record, struct plan_value_list *stack, size_t start, bool unique, size_t remaining);
enum : size_t { OPTIONS_SLOTS = 4096 };
enum : uint32_t { OPTIONS_AFTER = 64 };
struct plan_value *options_get(struct options *self, struct plan_value inner, bool unique, size_t remaining);
// Persisted root values and a chosen language need a preference store.
bool plan_root_settings_required(const struct plan *self);
// Find a record field's position by name within a record type.
struct size_option plan_field_index(const struct plan *self, uint32_t ty, struct slice name);
// Format a finite number as JSON, or `null` when non-finite.
void value_push_json_number(double n, struct builder *out);
// Read the four hexadecimal digits of one JSON `\u` escape (RFC 8259 §7).
struct u16_option value_json_hex4(struct scalar_list chars);
// Decode one scalar after `\u`, consuming a second escape for a surrogate pair.
struct scalar_option value_json_unicode_escape(struct scalar_list chars);
// Scan from `at` to the first quote, backslash or control byte, or the end of the input. The JSON
// reader and writer can skip whole UTF-8 sequences without decoding them.
size_t value_scan_plain_json_bytes(struct u8_list bytes, size_t at);
// Append `s` as a JSON string literal.
void value_quote_json(struct slice s, struct builder *out);
// Format a plan value as JSON with no type to hand: records positional.
void value_untyped_json(const struct plan_value *v, struct builder *out);
#endif

#ifdef EX_SHOP
enum { SHOP_LINES = EX_SHOP_VARIANTS ? EX_SHOP_VARIANTS : 1 };
typedef struct {
    char amount[32];
    Json money[2], amount_field;
} ShopCost;
typedef struct {
    ShopCost cost;
    Json product[3], merchandise[4], fields[4];
} ShopLineFields;
typedef struct {
    char id[24];
    const char *currency;
    int count;
    ShopCost cost;
    Json fields[5], lines, rows[SHOP_LINES];
    ShopLineFields line[SHOP_LINES];
} ShopCartView;
#endif

// Repair links when the model is copied, before any member is read.
typedef struct {
    Json record, cells[5];
    const Json *external;
    Region region;
    char id[128], message[CAP];
#ifdef EX_GRAPHQL
    char reason[CAP];
#endif
#if defined(EX_REMOTE_MUTATIONS) || defined(EX_SOURCE_PROBLEMS)
    const char *failure_code;
#endif
    int failed, pending;
    int count;
#ifdef EX_SHOP
    ShopCartView cart;
#endif
} Result;
#ifdef EX_SHOP
static void shop_cart_result(Result *reply);
#endif
[[maybe_unused]] static const Json *result_view(Result *r) {
    if(r->external) return r->external;
#ifdef EX_SHOP
    if (r->cart.id[0]) shop_cart_result(r);
#endif
#ifdef EX_ITEM_CODE
    if (r->record.kind == J_STRING) {
        r->record.text = r->message;
        return &r->record;
    }
#endif
    if (!r->count) return NULL;
    if (r->message[0]) r->cells[r->count - 1].text = r->message;
    if (r->id[0]) r->cells[0] = (Json){.kind = J_STRING, .key = "id", .text = r->id};
    r->record = r->count == 5 ? region_view(&r->region, r->cells) : provider_object(r->cells, r->count);
    return &r->record;
}
[[maybe_unused]] static const Json *result_error(Result *r) {
    if (!r->failed) return NULL;
    r->cells[0]=(Json){.kind=J_STRING,.key="message",.text=r->message};
    r->cells[1]=(Json){.kind=J_STRING,.key="reason",.text=""};
    const char *code = "error";
#if defined(EX_REMOTE_MUTATIONS) || defined(EX_SOURCE_PROBLEMS)
    if (r->failure_code) code = r->failure_code;
#endif
#ifdef EX_GRAPHQL
    if (*r->reason) r->cells[1].text=code=r->reason;
#endif
    r->cells[2]=(Json){.kind=J_STRING,.key="code",.text=code};
    r->record=provider_object(r->cells,3);
    return &r->record;
}
[[maybe_unused]] static void result_sent(Result *r, bool sent) {
    r->cells[0] = (Json){.kind = J_BOOL, .key = "sent", .number = sent};
    r->count = 1;
}
[[maybe_unused]] static void result_executor(Result *r) {
#ifdef __wasm__
    const char *label = "Wasm";
#else
    const char *label = "Native";
#endif
    r->cells[0] = (Json){.kind = J_STRING, .key = "label", .text = label};
    r->count = 1;
}
[[maybe_unused]] static const Json *probe_constants(const char *label, double multiplier) {
    static Result constants;
    constants.cells[0] = (Json){.kind = J_STRING, .key = "label", .text = label};
    constants.cells[1] = (Json){.kind = J_NUMBER, .key = "multiplier", .number = multiplier};
    constants.count = 2;
    return result_view(&constants);
}
[[maybe_unused]] static void result_probe(Result *r, const char *label, double input,
                                          double multiplier) {
    r->cells[0] = (Json){.kind = J_STRING, .key = "label", .text = label};
    r->cells[1] = (Json){.kind = J_NUMBER, .key = "input", .number = input};
    r->cells[2] = (Json){.kind = J_NUMBER, .key = "output", .number = number(input * multiplier)};
    r->count = 3;
}

// The sample transport supplies only Home over HTTP. The local catalog
// still checks its operations against the same declared API.
typedef struct {
    char *operation, *name, *key, *size, *sort, *reverse, *when, *next;
    Type variables, result;
    int limit, captures;
    Expr inputs[MAX_FIELDS];
} CatalogPage;
static CatalogPage collection_page, search_page;
static char *home_operation, *home_value = "shop_catalog_home";
static Type home_variables, home_type;
static int shop_home_slot, shop_after;

typedef struct {
    const char *name;
    Type variables, result;
    int variables_at;
    bool update;
} CatalogWrite;
static CatalogWrite catalog_writes[MAX_REQUESTS];
static int catalog_write_count;

static Type cart_reply_record(Type owner, const char *key, unsigned flags, int fields) {
    const Type *field = worker_field(worker_record(owner), key);
    const Shape *part = field ? worker_record(*field & ~flags) : NULL;
    if (!part || (*field & flags) != flags || part->count != fields)
        fail("expected a cart reply record with %d fields at '%s'", fields, key);
    return *field & ~flags;
}

static void cart_reply_cost(Type owner, const char *key) {
    Type cost = cart_reply_record(owner, "cost", 0, 1);
    Type money = cart_reply_record(cost, key, 0, 2);
    provider_field(money, "amount", STRING);
    provider_field(money, "currencyCode", STRING);
}

static void cart_reply_image(Type owner, const char *key) {
    Type image = cart_reply_record(owner, key, OPTIONAL, 2);
    provider_field(image, "url", STRING);
    provider_field(image, "altText", STRING | OPTIONAL);
}

// Each field in the declared reply needs a value from the local transport.
static void check_cart_reply(Type result) {
    Type errors = cart_reply_record(result, "userErrors", ARRAY, 2);
    if (worker_record(result)->count != 2 ||
        !RETURNS_FIELDS(errors, {"field", LIST | OPTIONAL}, {"message", STRING}))
        fail("unsupported cart reply or user error fields");
    Type cart = cart_reply_record(result, "cart", OPTIONAL, 5);
    provider_field(cart, "id", STRING);
    provider_field(cart, "checkoutUrl", STRING);
    provider_field(cart, "totalQuantity", NUMBER);
    cart_reply_cost(cart, "subtotalAmount");
    Type lines = cart_reply_record(cart, "lines", 0, 1);
    Type item = cart_reply_record(lines, "nodes", ARRAY, 4);
    provider_field(item, "id", STRING);
    provider_field(item, "quantity", NUMBER);
    cart_reply_cost(item, "totalAmount");
    Type variant = cart_reply_record(item, "merchandise", 0, 4);
    provider_field(variant, "id", STRING);
    provider_field(variant, "title", STRING);
    cart_reply_image(variant, "image");
    Type product = cart_reply_record(variant, "product", 0, 3);
    provider_field(product, "handle", STRING);
    provider_field(product, "title", STRING);
    cart_reply_image(product, "featuredImage");
}

static void catalog_cart_operation(const SourceDecl *s) {
    char pointer[CAP];
    int variables_at = -1;
    bool operation = false, query = false;
    for (int i = 0; i < s->count; ++i) {
        if (eq(s->params[i], "variables")) variables_at = i;
        if (eq(s->params[i], "operationName") && s->types[i] == STRING) operation = true;
        if (eq(s->params[i], "query") && s->types[i] == STRING) query = true;
    }
    if (s->count != 3 || variables_at < 0 || !operation || !query)
        fail("expected cart parameters operationName, query and variables for '%s'", s->name);
    if (!decoded_bytes(s->pointer, pointer)) fail("expected a cart response pointer for '%s'", s->name);
    bool create = eq(pointer, "/data/cartCreate");
    bool update = eq(pointer, "/data/cartLinesUpdate");
    if (!create && !update && !eq(pointer, "/data/cartLinesAdd"))
        fail("unsupported cart response pointer for '%s'", s->name);
    Type variables = s->types[variables_at];
    Type item = provider_row(variables, "lines", create ? 1 : 2, 2);
    if (!item || !RETURNS_FIELDS(item, {update ? "id" : "merchandiseId", STRING}, {"quantity", NUMBER}))
        fail("expected cart line variables for '%s'", s->name);
    if (!create) provider_field(variables, "cartId", STRING);
    check_cart_reply(s->result);
    catalog_writes[catalog_write_count++] = (CatalogWrite){s->name, variables, s->result, variables_at, update};
}

static const Shape *catalog_record_field(const Shape *shape, const char *key) {
    const Type *field = worker_field(shape, key);
    return field ? worker_record(*field & ~OPTIONAL) : NULL;
}

static bool catalog_node_list(const Shape *shape) {
    const Type *nodes = worker_field(shape, "nodes");
    return nodes && (*nodes & ARRAY) && worker_record(*nodes & ~ARRAY);
}

static void catalog_list_field(const Shape *shape, const char *key, ListBounds limits) {
    if (!shape) return;
    for (int i = 0; i < shape->count; ++i) {
        if (!eq(shape->fields[i], key) || !(shape->types[i] & ARRAY)) continue;
        // Empty lists still need a pass to check their row template.
        if (!limits.rows) limits.rows = 1;
        record_bounds(shape->fields[i], limits);
    }
}

// Attach the measured sizes to fields declared by this API. A projection
// can rename a field or use another result type without changing its limit.
static void catalog_limits(void) {
    const ShopInputs *s = shop_inputs;
    const Shape *home = worker_record(home_type);
    catalog_list_field(catalog_record_field(home, "collections"), "nodes", (ListBounds){.rows=s->collections});
    catalog_list_field(catalog_record_field(home, "products"), "nodes", (ListBounds){.rows=s->cards});
    for (int i = 0; i < catalog_write_count; ++i) {
        const Shape *reply = worker_record(catalog_writes[i].result);
        const Shape *cart = catalog_record_field(reply, "cart");
        catalog_list_field(catalog_record_field(cart, "lines"), "nodes", (ListBounds){.rows=s->variants});
    }
    const Shape *reply = worker_record(product_source.result);
    const Shape *product = catalog_record_field(reply, "product");
    catalog_list_field(reply, "productRecommendations", (ListBounds){.rows=s->cards});
    catalog_list_field(catalog_record_field(product, "images"), "nodes", (ListBounds){.rows=s->images});
    catalog_list_field(catalog_record_field(product, "variants"), "nodes", (ListBounds){.rows=s->choices});
    catalog_list_field(product, "options", (ListBounds){.rows=s->options, .nested=s->values});
    const Type *options = worker_field(product, "options");
    if (options) catalog_list_field(worker_record(*options & ~ARRAY), "optionValues",
                                    (ListBounds){.rows=s->filtered[0], .per_row=true});
}

typedef enum { POST_OTHER, POST_HOME, POST_COLLECTION, POST_SEARCH } CatalogRead;

static CatalogRead catalog_read(const SourceDecl *s) {
    char pointer[CAP];
    if (s->count != 3 || s->types[0] != STRING || s->types[1] != STRING ||
        !worker_record(s->types[2]) || !decoded_bytes(s->pointer, pointer) || !eq(pointer, "/data"))
        return POST_OTHER;
    const Shape *reply = worker_record(s->result);
    if (catalog_node_list(catalog_record_field(reply, "collections")) &&
        catalog_node_list(catalog_record_field(reply, "products"))) return POST_HOME;
    if (!reply || reply->count != 1) return POST_OTHER;
    Type variables = s->types[2];
    const Shape *category = catalog_record_field(reply, "collection");
    if (catalog_node_list(catalog_record_field(category, "products")) &&
        RETURNS_FIELDS(variables, {"handle", STRING}, {"first", NUMBER}, {"after", STRING | OPTIONAL},
                       {"sortKey", STRING}, {"reverse", BOOL})) return POST_COLLECTION;
    if (catalog_node_list(catalog_record_field(reply, "search")) &&
        RETURNS_FIELDS(variables, {"query", STRING}, {"first", NUMBER}, {"after", STRING | OPTIONAL}))
        return POST_SEARCH;
    return POST_OTHER;
}

// A shared POST endpoint can return several lists from a single operation.
// Bind the local adapter only when three distinct operations provide the reads.
static bool bind_catalog(char *id, const SourceDecl *ops, int count) {
    CatalogRead reads[MAX_REQUESTS];
    bool found[POST_SEARCH + 1] = {0};
    for (int i = 0; i < count; ++i) {
        reads[i] = catalog_read(&ops[i]);
        found[reads[i]] = true;
    }
    if (!found[POST_HOME] || !found[POST_COLLECTION] || !found[POST_SEARCH]) return false;
    if (shop_api) fail("expected a single catalog API");
    shop_app = true;
    shop_api = id;
    const char *samples = getenv("SAMPLE_DATA");
    shop_http = target && eq(target, "linux") && samples && eq(samples, "0");
    for (int i = 0; i < count; ++i) {
        SourceDecl s = ops[i];
        char *op = s.name + strlen(id) + 1;
        if (reads[i] == POST_OTHER) {
            const Shape *shape = worker_record(s.result);
            if (worker_field(shape, "cart") && worker_field(shape, "userErrors")) {
                catalog_cart_operation(&s);
            } else if (worker_field(shape, "product") && worker_field(shape, "productRecommendations")) {
                if (product_source.name) fail("duplicate product operation");
                product_source = s;
            } else fail("unsupported catalog operation '%s'", op);
        } else if (reads[i] == POST_HOME) {
            if (home_operation) fail("duplicate catalog Home operation");
            home_operation = op;
            home_variables = s.types[2];
            home_type = s.result;
            if (shop_http) {
                check_target_request(&s, op);
                if (source_count == MAX_REQUESTS) fail("too many sources");
                shop_home_source = &sources[source_count++];
                *shop_home_source = s;
            }
        } else {
            CatalogPage *page = reads[i] == POST_COLLECTION ? &collection_page : &search_page;
            if (page->operation) fail("duplicate catalog page operation '%s'", op);
            page->operation = op;
            page->result = s.result;
            page->variables = s.types[2];
        }
    }
    read_shop();
    catalog_limits();
    return true;
}

static void catalog_arguments(const char *operation) {
    need("(");
    for (int i = 0; i < 2; ++i) {
        if (end()) next();
        if (take(")")) fail("%s: argument %d is missing", operation, i + 1);
        as(expression(0), STRING);
        need(",");
    }
    if (end()) next();
}

static char *catalog_cart_send(int i, const char *operation) {
    const CatalogWrite *write = NULL;
    for (int j = 0; j < catalog_write_count; ++j)
        if (eq(catalog_writes[j].name, operation)) write = &catalog_writes[j];
    if (!write) fail("unknown catalog write '%s'", operation);
    if (mutations[i].type != write->result) fail("mutation type mismatch for '%s'", operation);
    if (mutations[i].parallel || refresh_after[i])
        fail("local cart mutations do not support parallel or refreshes");
    need("(");
    char *variables = NULL, *metadata = "";
    for (int k = 0; k < 3; ++k) {
        if (k) need(",");
        if (end()) next();
        if (take(")")) fail("%s: argument %d is missing", operation, k + 1);
        Expr arg = expression(0);
        if (k == write->variables_at) variables = as(arg, write->variables);
        else {
            // Evaluate computed arguments even though the local source does not execute GraphQL.
            const char *value = as(arg, STRING);
            if (*value != '"') metadata = format("%s(void)(%s);", metadata, value);
        }
    }
    if (end()) next();
    need(")");
    return format("%sshop_cart_write(&pending.shop_cart,&pending.replies[%d],%s,%d);"
                  "pending.completed=pending.replies[%d].failed?%d:%d;",
                  metadata, i, variables, write->update, i, mutations[i].failure ? -i - 1 : 0,
                  then_action[i] ? i + 1 : 0);
}

static void local_home(void) {
    catalog_arguments(home_operation);
    as(expression(0), home_variables);
    if (end()) next();
    need(")");
    int reads = 0;
    if (take("when")) {
        char *active = as(look_expression(&reads, true), BOOL);
        home_value = format("((%s)?shop_catalog_home:NULL)", active);
    }
    if (take("as")) {
        need("shape");
        if (type() != home_type) fail("incorrect response type for '%s'", home_operation);
    }
    if (take("else")) {
        need("empty"); need("("); need(")");
    }
    if (take("keep") && launch_dependency(reads))
        fail("[lower-resource-keep-identity] %s gate depends on runtime state", catalog_home);
    next();
}

// The local source forwards the original nodes but builds the surrounding
// records. A declared field it cannot supply must not silently become none.
static void catalog_reply_fields(Type type, const char *group) {
    const Shape *record = worker_record(type & ~OPTIONAL);
    if (!record) fail("expected a record for catalog field %s", group);
    for (int j = 0; j < record->count; ++j) {
        const char *key = record->fields[j];
        Type value = record->types[j] & ~OPTIONAL;
        if (eq(group, "pageInfo")) {
            if (eq(key, "hasNextPage") && value == BOOL) continue;
            if (eq(key, "endCursor") && value == STRING) continue;
        } else if (eq(group, "collection")) {
            if (value == STRING && (eq(key, "id") || eq(key, "title") || eq(key, "description"))) continue;
            if (eq(key, "products")) {
                catalog_reply_fields(value, key);
                continue;
            }
        } else {
            if (eq(group, "search") && eq(key, "totalCount") && value == NUMBER) continue;
            if (eq(key, "nodes") && (value & ARRAY) && worker_record(value & ~ARRAY)) continue;
            if (eq(key, "pageInfo")) {
                catalog_reply_fields(value, key);
                continue;
            }
        }
        fail("unsupported catalog field %s.%s", group, key);
    }
}

// A capture changes the identity of the chain even if the next token
// happens to be the same. The page window already compares its arguments.
static void catalog_captures(CatalogPage *page, int reads, int outer, int parameters) {
    if (reads_clock(reads)) fail("unsupported clock in a catalog cursor");
    for (int r = reads; r; r = look_reads[r].next) {
        if (look_reads[r].kind != BINDING_READ) continue;
        Binding *b = lookup(look_reads[r].name);
        if (!b || (b >= bindings + outer && b < bindings + parameters)) continue;
        Expr value = b->value;
        if (eq(value.code, page->key) || eq(value.code, page->size) ||
            (page->sort && eq(value.code, page->sort)) || (page->reverse && eq(value.code, page->reverse)))
            continue;
        if (!string_type(value.type) && value.type != NUMBER && value.type != BOOL)
            fail("expected a scalar capture in a catalog cursor, got '%s'", b->name);
        int i = 0;
        while (i < page->captures && !eq(page->inputs[i].code, value.code)) ++i;
        if (i == MAX_FIELDS) fail("too many catalog cursor captures");
        if (i == page->captures) page->inputs[page->captures++] = value;
    }
}

// The cursor is a parameter of the page operation, scoped to its resource.
static void catalog_page(CatalogPage *page, char *id, int level) {
    if (page->name) fail("duplicate catalog resource '%s'", id);
    page->name = id;
    catalog_arguments(page->operation);
    Type t = record_type();
    if (t != page->variables) fail("expected catalog variables for '%s'", page->operation);
    const Shape *shape = &shapes[t - RECORD];
    bool seen[MAX_FIELDS] = {0};
    char *token = NULL;
    bool collection = page == &collection_page;
    const Shape *result = worker_record(page->result);
    const char *field = collection ? "collection" : "search";
    if (!result || result->count != 1 || !eq(result->fields[0], field))
        fail("expected a catalog response with only %s", field);
    catalog_reply_fields(result->types[0], field);
    need("(");
    for (int i = 0; i < shape->count; ++i) {
        if (i) need(",");
        if (end()) next();
        int k = record_argument(shape, seen);
        const char *key = shape->fields[k];
        Type type = shape->types[k];
        if (eq(key, "after") && type == (STRING | OPTIONAL)) {
            token = name();
            continue;
        }
        char *value = as(expression(0), type);
        if (eq(key, "first") && type == NUMBER) page->size = value;
        else if (eq(key, collection ? "handle" : "query") && type == STRING) page->key = value;
        else if (collection && eq(key, "sortKey") && type == STRING) page->sort = value;
        else if (collection && eq(key, "reverse") && type == BOOL) page->reverse = value;
        else fail("unsupported catalog variable '%s'", key);
    }
    if (!token || !page->size || !page->key || (collection && (!page->sort || !page->reverse)))
        fail("missing catalog variables for '%s'", id);
    if (end()) next();
    need(")");
    if (end()) next();
    need(")");
    int member = block(level);
    need("pages");
    need(token);
    need(":");
    need("string");
    next();
    if (indent != member) fail("expected a cursor expression");
    need("next");
    bool pair = take("(");
    char *row = name();
    char *previous = NULL;
    if (pair) {
        need(",");
        previous = name();
        need(")");
    }
    need("=>");
    if (end()) fail("expected a cursor expression");
    int outer = bound, outer_scope = scope;
    scope = bound;
    bind(row, (Expr){page->result, "reply"}, false);
    if (previous) bind(previous, (Expr){STRING | OPTIONAL, "prior"}, false);
    scope = outer_scope;
    int reads = 0, parameters = bound;
    Expr value = look_expression(&reads, true);
    catalog_captures(page, reads, outer, parameters);
    bound = outer;
    if (value.type != (STRING | OPTIONAL) && !untyped_none(value))
        fail("expected an optional string for the catalog cursor");
    page->next = value.code;
    next();
    page->limit = page_options(member, INT_MAX, &page->when);
    if (indent > level) fail("unexpected catalog page clause");
}

static void emit_catalog_fields(void) {
    puts("ShopPages shop_pages[2];");
    if (product_resource_name) puts("const Json *shop_reply; int shop_rows;");
    const CatalogPage *pages[] = {&collection_page, &search_page};
    for (int i = 0; i < 2; ++i)
        for (int j = 0; j < pages[i]->captures; ++j) {
            Type type = pages[i]->inputs[j].type;
            if (string_type(type)) printf("char cursor%d_%d[CAP];\n", i, j);
            else printf("%s cursor%d_%d;\n", type == NUMBER ? "double" : "bool", i, j);
        }
}

static void emit_catalog_captures(const CatalogPage *page, int i) {
    for (int j = 0; j < page->captures; ++j) {
        Expr input = page->inputs[j];
        char *saved = format("model.cursor%d_%d", i, j);
        char *value = input.code;
        if (string_type(input.type)) {
            printf("if(!equal(%s,%s)){model.shop_pages[%d].count=0;copy_text(%s,%s);}\n",
                   saved, value, i, saved, value);
        } else {
            char *sign = input.type == NUMBER ? format("||__builtin_signbit(%s)!=__builtin_signbit(%s)", saved, value) : "";
            printf("if(%s!=%s%s){model.shop_pages[%d].count=0;%s=%s;}\n", saved, value, sign, i, saved, value);
        }
    }
}

static void emit_catalog_cursor(void) {
    puts("[[maybe_unused]] static void shop_next(int which) {\n"
         "ShopPages *pages=&pending.shop_pages[which];\n"
         "if(pages->more){++pages->count;pages->more=false;}\n}");
    printf("static const Json *shop_cursor(int which,const Json *reply,const Json *prior) {\n"
           "(void)reply; (void)prior;\n"
           "return which ? %s : %s;\n}\n", search_page.next, collection_page.next);
}

static void emit_catalog_scroll(void) {
    puts("static int shop_scroll_page(double x,double width) {");
    if (!catalog_scroll || !product_resource_name) {
        puts("(void)x;(void)width;return 0;}");
        return;
    }
    if (!catalog_page_key) fail("expected a unique numeric scroll position");
    printf("Json event=provider_object((Json[]){store_num(\"clientWidth\",width),store_num(\"scrollLeft\",x)},2);\n"
           "act%td(x,0,&event);\n"
           "double page=pending.%s;\n"
           "return !overflow && page>=0 && page<model.shop_rows "
           "&& page==(int)page && page!=%s;}\n",
           catalog_scroll-actions, catalog_page_key + strlen("model."), catalog_page_key);
}

static char *product_reply;

static bool product_resource(void) {
    char *start = p, *id = name();
    if (!product_source.name || !take("=") || !take(shop_api) || !take(".")) {
        p = start;
        return false;
    }
    char *source = format("%s.%s", shop_api, name());
    if (!eq(source, product_source.name)) {
        p = start;
        return false;
    }
    if (product_resource_name) fail("duplicate product resource");
    char pointer[CAP];
    if (product_source.count != 3 || !decoded_bytes(product_source.pointer, pointer) || !eq(pointer, "/data"))
        fail("expected product arguments and /data for '%s'", source);
    char *args = NULL;
    const char *key = NULL;
    need("(");
    for (int i = 0; i < product_source.count; ++i) {
        if (i) need(",");
        if (end()) next();
        Type t = product_source.types[i];
        char *arg = as(expression(0), t);
        if (t == STRING) continue;
        const Shape *variables = worker_record(t);
        if (args || !variables) fail("expected a single variables record for '%s'", source);
        args = arg;
        for (int j = 0; j < variables->count; ++j) {
            if (variables->types[j] != STRING) continue;
            if (key) fail("ambiguous product key for '%s'", source);
            key = variables->fields[j];
        }
    }
    if (!key) fail("missing product key for '%s'", source);
    if (end()) next();
    need(")");
    if (take("as")) {
        need("shape");
        if (type() != product_source.result) fail("incorrect response type for '%s'", source);
    }
    if (take("else")) {
        need("empty"); need("("); need(")");
    }
    next();
    product_reply = format("model.shop_reply=shop_raw_product(shop_product_index(field_text(%s,\"%s\")));", args, key);
    product_resource_name = id;
    bind(id, (Expr){product_source.result, "model.shop_reply"}, false);
    return true;
}

static void product_projection(Expr *value, int reads) {
    if (!product_resource_name || !worker_record(value->type) || !reads_name(reads, product_resource_name)) return;
    if (derives == MAX_LINES) fail("too many derives");
    char *key = format("d%d", derives);
    derived_values[derives] = (Expr){value->type, key};
    derive[derives++] = format("%s=%s;", key, value->code);
    value->code = key;
}

static bool product_scope(void) {
    // A stateful child belongs to the same visit even when it only receives
    // a scalar prop or an intermediate projection of the reply.
    for (int i = 0; i < bound; ++i)
        if (bindings[i].name == product_resource_name) return true;
    return false;
}

static void product_pages(int parent, Expr sequence) {
    while (parent >= 0 && !(nodes[parent].mask & EX_SCROLL_EVENT)) parent = nodes[parent].parent;
    if (parent < 0 || !product_scope()) return;
    char *rows;
    if (text_list(sequence.type)) rows = format("(%s)->count", sequence.code);
    else if (sequence.type & ARRAY) rows = format("json_count(%s)", sequence.code);
    else return;
    const char *projection = bounds_for(sequence.code).projection;
    catalog_page_list = projection ? projection : sequence.code;
    if (count == MAX_NODES) fail("too many nodes");
    component_values[count] = format("%smodel.shop_rows=%s;\n",
        component_values[count] ? component_values[count] : "", rows);
}

static void inactive_product_prop(char **keys, int argc, Position caller) {
    char *key = name();
    need(":");
    Type type;
    if (prop_type(&type, NULL).code) return;
    for (int j = 0; j < argc; ++j)
        if (eq(keys[j], key)) return;
    restore(caller);
    fail("missing prop '%s'", key);
}

static void inactive_product_call(char *id) {
    Component *def = inactive_component(id);
    if (!def) fail("unknown component '%s'", id);
    char *keys[64];
    int argc = inactive_call(def, keys);
    Position caller = position();
    restore(def->at);
    if (take("(") && !take(")")) {
        do { inactive_product_prop(keys, argc, caller); } while (take(","));
        need(")");
    }
    int member = block(0);
    if (take("slot")) {
        skip_line();
        while (indent > member) skip_line();
    }
    if (indent == member && take("props")) {
        int row = block(member);
        while (indent == row) {
            inactive_product_prop(keys, argc, caller);
            next();
        }
    }
    restore(caller);
}

// Nested match patterns can resemble component calls. Only check their bodies.
static void inactive_product_view(int level, bool patterns) {
    enter();
    while (indent == level) {
        bool nested = !patterns && take("match");
        if (!patterns && !nested && isupper((unsigned char)*p)) {
            char *id = name();
            if (take("(")) inactive_product_call(id);
        }
        skip_line();
        if (indent > level) inactive_product_view(indent, nested);
    }
    --depth;
}

// The local transport completes synchronously. Only the successful arm can mount.
static bool product_match(int parent, int level, char *visible) {
    if (!product_resource_name) return false;
    char *start = p;
    space();
    Binding *resource = alpha(*p) ? lookup(name()) : NULL;
    if (!resource || resource->name != product_resource_name) {
        p = start;
        return false;
    }
    int arm = block(level);
    Match patterns = {0};
    bool has_ok = false;
    while (indent == arm) {
        if (patterns.wildcard) fail("unreachable arm after wildcard");
        take("case");
        int saved = bound;
        bool mount;
        if (take("_")) {
            patterns.wildcard = true;
            mount = !has_ok;
        } else {
            if (take("Outcome")) need(".");
            char *id = name();
            matched(&patterns, id);
            mount = eq(id, "Ok");
            if (mount || eq(id, "Failed")) {
                need("(");
                if (mount) {
                    match_binding(saved, resource->value);
                    if (bound > saved) check_binding_name(bindings[saved].name);
                } else check_binding_name(name());
                take(",");
                need(")");
            } else if (eq(id, "Pending")) {
                if (take("(")) need(")");
            } else fail("unknown product outcome '%s'", id);
            if (mount) has_ok = true;
        }
        int child = block(arm);
        if (mount) view(parent, child, visible);
        else inactive_product_view(child, false);
        bound = saved;
    }
    if (!patterns.wildcard && patterns.count != 3) fail("incomplete product match on '%s'", resource->name);
    return true;
}

static void emit_catalog_read(void) {
    const CatalogPage *c = &collection_page, *s = &search_page;
    if (!router || !c->name || !s->name) fail("missing catalog routes or resources");
    emit_catalog_captures(c, 0);
    emit_catalog_captures(s, 1);
    printf("shop_render(model.shop_pages,%s,%s,%s,%s,"
           "%s,%s,%d,%s,%s,%d,%s);\n",
           s->key, c->sort, c->reverse, home_value,
           c->key, c->size, c->limit, c->when ? c->when : "1",
           s->size, s->limit, s->when ? s->when : "1");
    if (product_reply) puts(product_reply);
}

static int catalog_page_index(const char *key) {
    if (collection_page.name && eq(key, collection_page.name)) return 0;
    if (search_page.name && eq(key, search_page.name)) return 1;
    return -1;
}

static bool catalog_resource(int level) {
    char *start = p;
    char *id = name();
    if (!take("=") || !take(shop_api) || !take(".")) {
        p = start;
        return false;
    }
    if (lookup(id)) fail("duplicate catalog resource '%s'", id);
    char *op = name();
    if (eq(op, home_operation) && !catalog_home) {
        catalog_home = id;
        if (shop_http) {
            p = start;
            shop_home_slot = resource_count;
            resource_decl();
            if (resource_count != shop_home_slot + 1 ||
                resources[shop_home_slot].source != shop_home_source) fail("expected Home resource");
            home_value = format("source_value(&resources[%d])", shop_home_slot);
        } else {
            local_home();
            bind(id, (Expr){home_type, home_value}, false);
        }
    } else {
        int index = eq(op, collection_page.operation) ? 0 : eq(op, search_page.operation) ? 1 : -1;
        if (index < 0) fail("unknown catalog operation '%s'", op);
        CatalogPage *page = index ? &search_page : &collection_page;
        if (page->name) fail("duplicate catalog resource for '%s'", op);
        catalog_page(page, id, level);
        bind(id, (Expr){page->result | ARRAY, format("(&model.shop_pages[%d].data)", index)}, false);
    }
    shop_after = derives;
    return true;
}

static bool catalog_status(const char *id, const char *status, Expr *value) {
    int page = catalog_page_index(id);
    if (page < 0 && (shop_http || !catalog_home || !eq(id, catalog_home))) return false;
    char *code = "0";
    if (eq(status, "current")) {
        code = page < 0 ? format("(%s!=NULL)", home_value) : format("(model.shop_pages[%d].data.count!=0)", page);
    } else if (!eq(status, "pending") && !eq(status, "failed")) {
        if (page < 0) fail("%s requires a paginated resource", status);
        if (eq(status, "hasMore")) code = format("model.shop_pages[%d].more", page);
        else if (eq(status, "capped")) code = format("model.shop_pages[%d].capped", page);
        else if (!eq(status, "pendingMore") && !eq(status, "failedMore"))
            fail("unsupported catalog status '%s'", status);
    }
    *value = (Expr){BOOL, code};
    return true;
}

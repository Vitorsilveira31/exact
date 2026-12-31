// Classify bundled replies by their payload. Search and cart fixtures belong
// to the reference service and must not become additional catalog items.
#ifndef _WIN32
#include <sys/stat.h>
#endif

typedef enum { CATALOG_HOME, CATALOG_PAGE, CATALOG_PRODUCT } CatalogKind;
enum { CATALOG_OPTIONS = 10 };
typedef struct {
    CatalogKind kind;
    const char *key, *bytes;
    int length, values;
} CatalogReply;
typedef struct {
    int files, pages, products, items, variants, collections, cards, images, options, choices;
    int values[CATALOG_OPTIONS], filtered[CATALOG_OPTIONS];
    int data_bytes, data_values, map_bytes, map_values;
    CatalogReply replies[JSON_VALUES];
    const char *product_ids[JSON_VALUES], *variant_ids[100];
    const char *codes[JSON_VALUES], *handles[JSON_VALUES];
    int code_count;
} ShopInputs;
static ShopInputs *shop_inputs;

// The source field and each projected field have independent declaration
// identities. Constructors on different paths must agree on a safe upper bound.
static void catalog_field_bounds(const char *key, char *value) {
    if (eq(value, "NULL") || empty_literal((Expr){LIST, value})) return;
    ListBounds before = bounds_for(key), next = bounds_for(value);
    if (before.rows < 0) return;
    if (next.rows <= 0) next = (ListBounds){.rows=-1};
    else if (before.rows) {
        if (before.rows > next.rows) next.rows = before.rows;
        if (before.nested != next.nested) next.nested = NULL;
        if (!before.per_row) next.per_row = false;
    }
    if (next.rows != before.rows || next.nested != before.nested || next.per_row != before.per_row)
        record_bounds(key, next);
}

static void catalog_filter_bounds(const char *source, const char *result) {
    ListBounds limits = bounds_for(source);
    // A surviving row at index i can come from any input index >= i.
    if (shop_inputs && limits.nested == shop_inputs->values) limits.nested = shop_inputs->filtered;
    record_bounds(result, limits);
}

// Size each direct projection independently. Two lists of the same record
// type can have different bounds, such as recommendations and grid rows.
static void catalog_projection(const char *key, const char *object, const char *list) {
    ListBounds limits = bounds_for(key);
    if (limits.rows <= 0) return;
    if (limits.per_row && record_rows(object) > 0) limits.rows = record_rows(object);
    limits.projection = key;
    record_bounds(list, limits);
}

static int catalog_cells(const Json *value) {
    int n = 1;
    for (const Json *v = value->first; v; v = v->next) n += catalog_cells(v);
    return n;
}

static const Json *catalog_nodes(const Json *row, const char *field) {
    return json_member(json_member(row, field), "nodes");
}

static void catalog_rows(const Json *rows, int *maximum, int limit, const char *field, const char *file) {
    if (!rows) return;
    if (rows->kind != J_ARRAY || rows->count > limit)
        fail("expected at most %d %s in %s", limit, field, file);
    for (const Json *v = rows->first; v; v = v->next)
        if (v->kind != J_OBJECT) fail("expected %s to contain objects in %s", field, file);
    if (rows->count > *maximum) *maximum = rows->count;
}

static const char *catalog_id(const Json *item, const char *field, const char *file) {
    const char *value = json_text(json_member(item, field));
    if (!*value || strlen(value) >= CAP) fail("missing or oversized product %s in %s", field, file);
    return value;
}

static void catalog_product(ShopInputs *s, CatalogReply *reply, const Json *data, const char *file) {
    const Json *product = json_member(data, "product");
    const char *id = catalog_id(product, "id", file);
    const char *handle = catalog_id(product, "handle", file);
    for (int i = 0; i < s->products; ++i)
        if (eq(s->product_ids[i], id)) fail("duplicate catalog product id in %s", file);
    for (int i = 0; i < s->files; ++i)
        if (s->replies[i].kind == CATALOG_PRODUCT && eq(s->replies[i].key, handle))
            fail("duplicate catalog product handle in %s", file);
    s->product_ids[s->products++] = format("%s", id);
    reply->kind = CATALOG_PRODUCT;
    reply->key = format("%s", handle);
    const Json *variants = catalog_nodes(product, "variants");
    const Json *options = json_member(product, "options");
    catalog_rows(catalog_nodes(product, "images"), &s->images, 10, "images", file);
    catalog_rows(json_member(data, "productRecommendations"), &s->cards, 10, "recommendations", file);
    catalog_rows(options, &s->options, CATALOG_OPTIONS, "options", file);
    int index = 0;
    for (const Json *o = options ? options->first : NULL; o; o = o->next, ++index)
        catalog_rows(json_member(o, "optionValues"), &s->values[index], 100, "option values", file);
    catalog_rows(variants, &s->choices, 100, "variants", file);
    for (const Json *v = variants ? variants->first : NULL; v; v = v->next) {
        const char *key = catalog_id(v, "id", file);
        if (s->variants == 100) fail("catalog exceeds 100 variants in %s", file);
        for (int j = 0; j < s->variants; ++j)
            if (eq(s->variant_ids[j], key)) fail("duplicate catalog variant id in %s", file);
        s->variant_ids[s->variants++] = format("%s", key);
    }
}

static void catalog_file(ShopInputs *s, const char *name) {
    size_t len = strlen(name);
    if (name[0] == '.' || len <= 5 || !eq(name + len - 5, ".json")) return;
    const char *file = format("data/%s", name);
#ifndef _WIN32
    struct stat st;
    const char *slash = strrchr(path, '/');
    const char *full = format("%.*s%s", slash ? (int)(slash + 1 - path) : 0, path, file);
    if (lstat(full, &st) || !S_ISREG(st.st_mode)) fail("expected a regular catalog file at %s", file);
#endif
    char bytes[JSON_BYTES];
    Document doc;
    int n = read_bundle_file(bytes, sizeof bytes, file);
    const Json *root = json_read(&doc, bytes, n);
    if (!root) fail("invalid or oversized catalog response in %s", file);
    const Json *data = json_member(root, "data");
    const Json *codes = json_member(data, "itemCodes");
    if (codes) {
        if (codes->kind != J_OBJECT || s->code_count) fail("expected one itemCodes object in %s", file);
        for (const Json *v = codes->first; v; v = v->next) {
            const char *handle = json_text(v);
            if (!*v->key || !*handle || strlen(v->key) >= CAP || strlen(handle) >= CAP)
                fail("expected an item code and product handle in %s", file);
            s->codes[s->code_count] = data_string(v->key, (int)strlen(v->key));
            s->handles[s->code_count++] = data_string(handle, (int)strlen(handle));
        }
    }
    const Json *collections = json_member(data, "collections");
    const Json *collection = json_member(data, "collection");
    if (!collections && !collection && !json_member(data, "product")) return;
    if (s->files == JSON_VALUES) fail("too many catalog replies in %s", file);
    CatalogReply reply = {.key=""};
    if (collections) {
        if (s->files != s->pages + s->products) fail("duplicate catalog Home in %s", file);
        reply.kind = CATALOG_HOME;
        const Json *categories = json_member(collections, "nodes");
        const Json *best = catalog_nodes(data, "products");
        if (!categories || !best) fail("expected collections.nodes and products.nodes in %s", file);
        catalog_rows(categories, &s->collections, 20, "collections", file);
        catalog_rows(best, &s->cards, 10, "featured products", file);
        s->items += best->count;
    } else if (collection) {
        reply.kind = CATALOG_PAGE;
        const Json *products = json_member(collection, "products");
        const Json *rows = json_member(products, "nodes");
        if (!rows || rows->kind != J_ARRAY) fail("expected collection.products.nodes array in %s", file);
        for (const Json *row = rows->first; row; row = row->next)
            if (row->kind != J_OBJECT) fail("expected a product object in %s", file);
        s->items += rows->count;
        const Json *info = json_member(products, "pageInfo");
        reply.key = format("%s", json_text(json_member(info, "endCursor")));
        ++s->pages;
    } else {
        catalog_product(s, &reply, data, file);
    }
    if (s->items > JSON_VALUES) fail("catalog exceeds %d searchable products in %s", JSON_VALUES, file);
    reply.bytes = format("%s", bytes);
    reply.length = n;
    reply.values = catalog_cells(root);
    // One flattened projection can span every page and the featured items.
    // Reserve the encoded size to allow for keys and formatted display values.
    if (reply.kind != CATALOG_PRODUCT) {
        s->map_bytes += n + 1;
        s->map_values += reply.values;
    }
    s->data_bytes += n + 1;
    s->data_values += reply.values;
    s->replies[s->files++] = reply;
}

static int catalog_order(const void *left, const void *right) {
    const CatalogReply *a = left, *b = right;
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    if (a->kind == CATALOG_PAGE && strlen(a->key) != strlen(b->key))
        return strlen(a->key) < strlen(b->key) ? -1 : 1;
    int order = strcmp(a->key, b->key);
    return order ? order : strcmp(a->bytes, b->bytes);
}

static void read_shop(void) {
    ShopInputs *s = calloc(1, sizeof *s);
    if (!s) fail("cannot allocate catalog inputs");
    const char *slash = strrchr(path, '/');
    const char *dir = format("%.*sdata", slash ? (int)(slash + 1 - path) : 0, path);
#ifdef _WIN32
    struct _finddata_t file;
    intptr_t search = _findfirst(format("%s/*.json", dir), &file);
    if (search == -1) fail("cannot read %s", dir);
    do { catalog_file(s, file.name); } while (_findnext(search, &file) == 0);
    _findclose(search);
#else
    DIR *entries = opendir(dir);
    if (!entries) fail("cannot read %s", dir);
    struct dirent *file;
    while ((file = readdir(entries))) catalog_file(s, file->d_name);
    closedir(entries);
#endif
    if (s->files == s->pages + s->products) fail("missing catalog Home response in %s", dir);
    if (shop_http) {
        s->collections = 20;
        s->cards = 10;
    }
    // Construct all values before the view chooses which lists to display.
    int maximum = 0;
    for (int i = s->options; i-- > 0;) {
        if (!s->values[i]) s->values[i] = 1;
        if (s->values[i] > maximum) maximum = s->values[i];
        s->filtered[i] = maximum;
        if (s->values[i] > projected_strings) projected_strings = s->values[i];
    }
    qsort(s->replies, s->files, sizeof *s->replies, catalog_order);
    shop_inputs = s;
}

static void emit_shop_config(const ShopInputs *s) {
    puts("#define EX_SHOP 1");
    if (s->code_count) {
        printf("#define EX_SHOP_CODES ");
        for (int i = 0; i < s->code_count; ++i)
            printf("{%s,%s},", s->codes[i], s->handles[i]);
        putchar('\n');
    }
    printf("#define EX_SHOP_ITEMS %d\n", s->items ? s->items : 1);
    printf("#define EX_SHOP_PAGES %d\n", s->pages);
    printf("#define EX_SHOP_PRODUCTS %d\n", s->products);
    printf("#define EX_SHOP_VARIANTS %d\n", s->variants);
    printf("#define EX_SHOP_DATA_BYTES %d\n", s->data_bytes);
    printf("#define EX_SHOP_DATA_VALUES %d\n", s->data_values);
    printf("#define EX_MAP_INPUT_VALUES %d\n", s->map_values);
    printf("#define EX_MAP_INPUT_BYTES %d\n", s->map_bytes);
}

static void emit_shop(const ShopInputs *inputs) {
    puts("static const ShopReply shop_data[]={");
    for (int i = 0; i < inputs->files; ++i) {
        const CatalogReply *r = &inputs->replies[i];
        printf("{\"");
        for (int j = 0; j < r->length; ++j) {
            unsigned char c = r->bytes[j];
            if (c == '"' || c == '\\') putchar('\\');
            if (c < 32 || c > 126 || c == '?') printf("\\%03o", c);
            else putchar(c);
        }
        printf("\",%d,%d},\n", r->length, r->values);
    }
    puts("};");
}

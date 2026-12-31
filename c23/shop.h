#ifdef EX_ITEM_CODE
// The item-code provider trims with its host's whitespace rules.
static int item_code_space(unsigned u) {
#ifdef EX_ITEM_CODE_ANDROID
    return u != 0xfeff && (whitespace(u) || (u >= 0x1c && u <= 0x1f));
#elif defined(EX_ITEM_CODE_LINUX)
    return u != 0xfeff && (whitespace(u) || u == 0x85);
#elif defined(EX_ITEM_CODE_APPLE)
    return u != 0xfeff && (whitespace(u) || u == 0x85 || u == 0x200b);
#else
    return whitespace(u);
#endif
}
static void item_normalize(Result *reply, const char *value) {
    *reply = (Result){.record.kind=J_STRING};
    trim_by(reply->message, value, item_code_space);
    for (char *q = reply->message; *q; ++q)
        if (*q >= 'a' && *q <= 'z') *q -= 32;
}
#endif

// The bundled catalog is read-only. Each visit projects the current page,
// selection and cart from its sources.
#ifdef EX_SHOP
enum { SHOP_ITEMS=EX_SHOP_ITEMS, SHOP_VARIANTS=EX_SHOP_VARIANTS };
typedef struct { const char *bytes; int length, values; } ShopReply;
static const Json *shop_catalog_home, *shop_catalog_collection, *shop_items[SHOP_ITEMS];
static int shop_collection_size, shop_item_count;
static const Json *shop_details[EX_SHOP_PRODUCTS ? EX_SHOP_PRODUCTS : 1];
static int shop_version;
typedef enum { SHOP_FEATURED, SHOP_BEST_SELLING, SHOP_PRICE } ShopOrder;
typedef struct {
    char key[CAP];
    int size, limit, count;
    Json data;
    ShopOrder order;
    bool reverse, more, capped;
} ShopPages;
// The smallest pages use one node and ten wrapper cells in a collection,
// one node and seven in search.
static Json shop_cells[512 + 19 * SHOP_ITEMS];
static char shop_bytes[65536];
static int shop_used,shop_at;
static const char *field_text(const Json *row,const char *key) {
    return json_text(json_member(row,key));
}
static const Json *shop_nodes(const Json *row,const char *key) {
    return json_member(json_member(row,key),"nodes");
}
static const char *shop_copy(const char *s) {
    if(shop_at>=(int)sizeof shop_bytes){overflow=1;return "";}
    int n=shop_at;
    shop_at=append_text(shop_bytes,sizeof shop_bytes,n,s)+1;
    return shop_bytes+n;
}
static Json *shop_reserve(int count) {
    if(count<0 || shop_used+count>(int)(sizeof shop_cells/sizeof shop_cells[0])) {
        // A collection object has four fields, even for an empty grid.
        static Json fallback[SHOP_ITEMS > 4 ? SHOP_ITEMS : 4];
        overflow=1;return fallback;
    }
    int first=shop_used;
    shop_used+=count;
    return shop_cells+first;
}
static Json shop_record(const Json *fields,int count) {
    Json *cells=shop_reserve(count);
    for(int i=0;i<count;++i)cells[i]=fields[i];
    return provider_object(cells,count);
}
#define SHOP_OBJECT(...) shop_record((Json[]){__VA_ARGS__},(int)(sizeof (Json[]){__VA_ARGS__}/sizeof(Json)))
static Json store_str(const char *key,const char *s) {return (Json){.key=key,.kind=J_STRING,.text=s};}
static Json store_num(const char *key,double n) {return (Json){.key=key,.kind=J_NUMBER,.number=n};}
static Json shop_list(const char *key,Json *rows,int n) {
    for(int i=0;i<n;++i)rows[i].next=i+1<n?rows+i+1:NULL;
    return (Json){.kind=J_ARRAY,.count=n,.first=n?rows:NULL,.key=key};
}
static int shop_price(const Json *money) {
    const char *s=field_text(money,"amount");
    int n=0;
    while(*s>='0' && *s<='9' && n<100000)n=n*10+(*s++-'0');
    n*=100;
    if(*s=='.') {
        ++s;
        if(*s>='0' && *s<='9')n+=(*s++-'0')*10;
        if(*s>='0' && *s<='9')n+=*s-'0';
    }
    return n;
}
static int card_price(const Json *row,const char *key) {
    return shop_price(json_member(json_member(row,key),"minVariantPrice"));
}
static const char *shop_title(const Json *xs,const char *handle) {
    for(const Json *v=xs?xs->first:NULL;v;v=v->next)
        if(equal(field_text(v,"handle"),handle))return field_text(v,"title");
    return "";
}
static bool shop_window(ShopPages *pages,const char *key,double first,int limit,bool enabled) {
    pages->data=(Json){.kind=J_ARRAY};
    pages->more=pages->capped=false;
    if(!enabled) {
        pages->count=0;
        return false;
    }
    if(!(first>=1 && first<=2147483647. && (int)first==first && limit>0)) {
        overflow=1;
        return false;
    }
    int size=(int)first;
    if(!pages->count || size!=pages->size || limit!=pages->limit || !equal(key,pages->key)) {
        copy_text(pages->key,key);
        pages->size=size;
        pages->limit=limit;
        pages->count=1;
    }
    return true;
}
static const Json *shop_cursor(int which,const Json *reply,const Json *prior);
static void shop_replies(ShopPages *pages,const Json **items,int total,const Json *info,const char *title) {
    bool search=title==NULL;
    Json *replies=shop_reserve(pages->count);
    const Json *prior=NULL;
    int offset=0;
    for(int j=0;j<pages->count;++j) {
        int n=total-offset;
        if(n>pages->size)n=pages->size;
        Json nodes;
        if(!record_cells(&nodes,shop_reserve(n),items+offset,n))return;
        nodes.key="nodes";
        offset+=n;
        char tail[20]="-",token[CAP];
        integer_text(tail+1,offset);
        lower_text(token,pages->key);
        join(token,token,tail);
        Json page_info=SHOP_OBJECT(((Json){.key="hasNextPage",.kind=J_BOOL,.number=offset<total}),
                                   store_str("endCursor",shop_copy(token)));
        Json meta=nested_object("pageInfo",&page_info);
        if(search) {
            Json result=SHOP_OBJECT(nodes,store_num("totalCount",total),meta);
            replies[j]=SHOP_OBJECT(nested_object("search",&result));
        } else {
            Json products=SHOP_OBJECT(nodes,meta);
            Json collection=SHOP_OBJECT(store_str("id",field_text(info,"id")),store_str("title",title),
                store_str("description",field_text(info,"description")),nested_object("products",&products));
            replies[j]=SHOP_OBJECT(nested_object("collection",&collection));
        }
        const Json *cursor=shop_cursor(search,replies+j,prior);
        // The local source accepts only the end cursor it issued for this page.
        if(cursor && (cursor->kind!=J_STRING || !equal(json_text(cursor),token))) {
            overflow=1;
            return;
        }
        if(!cursor || offset==total) {
            pages->count=j+1;
            break;
        }
        prior=json_member(&page_info,"endCursor");
        if(j+1==pages->count) {
            pages->more=pages->count<pages->limit;
            pages->capped=!pages->more;
        }
    }
    pages->data=shop_list(NULL,replies,pages->count);
}
static void shop_grid(ShopPages *pages,const Json *home,const char *handle,const char *sort_key,
                      bool reverse,double size,int limit,bool enabled) {
    ShopOrder order=SHOP_FEATURED;
    if(equal(sort_key,"PRICE"))order=SHOP_PRICE;
    else if(equal(sort_key,"BEST_SELLING"))order=SHOP_BEST_SELLING;
    else if(enabled && !equal(sort_key,"COLLECTION_DEFAULT")) {
        overflow=1;
        return;
    }
    if(pages->reverse!=reverse || pages->order!=order) pages->count=0;
    if(!shop_window(pages,handle,size,limit,enabled))return;
    pages->reverse=reverse;
    pages->order=order;
    const Json *rows[SHOP_ITEMS],*info=shop_catalog_collection;
    bool price=order==SHOP_PRICE;
    for(int i=0;i<shop_collection_size;++i) {
        const Json *item=shop_items[reverse?shop_collection_size-1-i:i];
        int j=i,key=price?card_price(item,"priceRange"):0;
        while(j>0 && price) {
            int prev=card_price(rows[j-1],"priceRange");
            if(reverse?prev>=key:prev<=key)break;
            rows[j]=rows[j-1];--j;
        }
        rows[j]=item;
    }
    const char *title=shop_title(shop_nodes(home,"collections"),pages->key);
    if(!*title)title=field_text(info,"title");
    shop_replies(pages,rows,shop_collection_size,info,title);
}
static void shop_lookup(ShopPages *pages,const char *query,double size,int limit,bool enabled) {
    if(!shop_window(pages,query,size,limit,enabled))return;
    char term[CAP],title[CAP];
    lower_text(term,query);
    const char *handle = NULL;
#ifdef EX_SHOP_CODES
    static const char *const codes[][2] = {EX_SHOP_CODES};
    for (size_t j = 0; j < sizeof codes / sizeof *codes; ++j)
        if (equal(term, lower_text(title, codes[j][0]))) {
            handle = codes[j][1];
            break;
        }
#endif
    int total=0;
    const Json *matches[SHOP_ITEMS];
    for(int i=0;i<shop_item_count;++i) {
        const Json *item=shop_items[i];
        if (handle ? !equal(handle,field_text(item,"handle")) :
            !search(lower_text(title,field_text(item,"title")),term,0)) continue;
        matches[total++]=item;
    }
    shop_replies(pages,matches,total,NULL,NULL);
}
static const Json *shop_raw_product(int product) {
    return product >= 0 && product < EX_SHOP_PRODUCTS ? shop_details[product] : NULL;
}
static const Json *shop_source_product(int product) {
    return json_member(shop_raw_product(product), "product");
}
static int shop_product_index(const char *handle) {
    for (int i = 0; i < EX_SHOP_PRODUCTS; ++i)
        if (equal(handle, field_text(shop_source_product(i), "handle"))) return i;
    return -1;
}

typedef struct {
    const Json *product, *variant;
    int quantity;
} ShopLine;
typedef struct {
    int serial, count;
    const char *currency;
    ShopLine lines[SHOP_LINES];
} ShopCart;

static bool shop_find_merchandise(ShopLine *line, const char *id) {
    for (int i = 0; i < EX_SHOP_PRODUCTS; ++i) {
        const Json *product = shop_source_product(i);
        const Json *variants = shop_nodes(product, "variants");
        for (const Json *v = variants ? variants->first : NULL; v; v = v->next)
            if (equal(field_text(v, "id"), id) && json_num(json_member(v, "availableForSale"))) {
                *line = (ShopLine){.product = product, .variant = v};
                return true;
            }
    }
    return false;
}

static bool shop_change_line(ShopCart *order, const Json *change, bool update) {
    const char *id = field_text(change, update ? "id" : "merchandiseId");
    const Json *quantity = json_member(change, "quantity");
    double n = json_num(quantity);
    if (!*id || !quantity || quantity->kind != J_NUMBER ||
        !(n >= (update ? 0 : 1) && n <= 2147483647. && n == (int)n)) return false;
    int i = 0;
    while (i < order->count && !equal(field_text(order->lines[i].variant, "id"), id)) ++i;
    if (i == order->count) {
        if (update || i >= SHOP_VARIANTS || !shop_find_merchandise(&order->lines[i], id)) return false;
        ++order->count;
    }
    if (!update) n += order->lines[i].quantity;
    if (n > 2147483647.) return false;
    if (n == 0) {
        --order->count;
        for (; i < order->count; ++i) order->lines[i] = order->lines[i + 1];
    } else order->lines[i].quantity = (int)n;
    return true;
}

// Convert the same two decimal places shown by the price label to integer
// cents before adding lines. Keep the subtotal exactly representable.
static const double shop_max_cents = 9007199254740991.;
static bool shop_line_cents(const ShopLine *line, double *cents) {
    const Json *money = json_member(line->variant, "price");
    double price = 0;
    if (!parse_decimal(field_text(money, "amount"), &price) ||
        !(price >= 0 && price <= shop_max_cents / 100)) return false;
    char text[32];
    decimal_fixed(text, price, 2, false);
    double units = 0;
    for (const char *p = text; *p; ++p)
        if (*p != '.') units = units * 10 + (*p - '0');
    *cents = units * line->quantity;
    return *cents <= shop_max_cents;
}
static Json shop_cost(ShopCost *out, const char *key, const char *currency) {
    out->money[0] = store_str("amount", out->amount);
    out->money[1] = store_str("currencyCode", currency);
    out->amount_field = provider_object(out->money, 2);
    out->amount_field.key = key;
    Json cost = provider_object(&out->amount_field, 1);
    cost.key = "cost";
    return cost;
}
static void shop_line(ShopLineFields *row, const ShopLine *line, double cents) {
    const Json *item = line->product, *v = line->variant;
    const Json *featured = json_member(item, "featuredImage");
    if (!featured || featured->kind == J_NULL) featured = json_item(shop_nodes(item, "images"), 0);
    row->product[0] = store_str("handle", field_text(item, "handle"));
    row->product[1] = store_str("title", field_text(item, "title"));
    row->product[2] = nested_object("featuredImage", featured);
    row->merchandise[0] = store_str("id", field_text(v, "id"));
    row->merchandise[1] = store_str("title", field_text(v, "title"));
    row->merchandise[2] = nested_object("image", json_member(v, "image"));
    row->fields[0] = store_str("id", field_text(v, "id"));
    row->fields[1] = store_num("quantity", line->quantity);
    decimal_fixed(row->cost.amount, cents, 2, true);
}

// Links into a pending response cannot survive a copy or a refused turn.
// Only references into the immutable catalog can be shared between replies.
static void shop_cart_result(Result *reply) {
    ShopCartView *out = &reply->cart;
    for (int i = 0; i < out->count; ++i) {
        ShopLineFields *row = &out->line[i];
        row->merchandise[3] = provider_object(row->product, 3);
        row->merchandise[3].key = "product";
        row->fields[2] = shop_cost(&row->cost, "totalAmount", out->currency);
        row->fields[3] = provider_object(row->merchandise, 4);
        row->fields[3].key = "merchandise";
        out->rows[i] = provider_object(row->fields, 4);
    }
    out->lines = shop_list("nodes", out->rows, out->count);
    out->fields[0] = store_str("id", out->id);
    out->fields[3] = shop_cost(&out->cost, "subtotalAmount", out->currency);
    out->fields[4] = provider_object(&out->lines, 1);
    out->fields[4].key = "lines";
    reply->cells[0] = provider_object(out->fields, 5);
    reply->cells[0].key = "cart";
    reply->cells[1] = (Json){.kind = J_ARRAY, .key = "userErrors"};
}

static bool shop_cart_apply(ShopCart *cart, Result *reply, const Json *variables, bool update) {
    const Json *changes = json_member(variables, "lines");
    if (!changes || changes->kind != J_ARRAY) return false;
    ShopCart next = *cart;
    if (!json_member(variables, "cartId")) {
        if (update || next.serial == 2147483647) return false;
        next = (ShopCart){.serial = next.serial + 1, .currency = ""};
    } else {
        char id[24];
        if (!next.serial || !equal(field_text(variables, "cartId"), integer_text(id, next.serial)))
            return false;
    }
    for (const Json *v = changes->first; v; v = v->next)
        if (!shop_change_line(&next, v, update)) return false;

    double subtotal = 0, cents[SHOP_LINES];
    int quantity = 0;
    for (int i = 0; i < next.count; ++i) {
        const ShopLine *line = &next.lines[i];
        const char *code = field_text(json_member(line->variant, "price"), "currencyCode");
        if (!*code || (i && !equal(code, next.currency))) return false;
        next.currency = code;
        if (!shop_line_cents(line, &cents[i]) || subtotal + cents[i] > shop_max_cents ||
            quantity > 2147483647 - line->quantity) return false;
        subtotal += cents[i];
        quantity += line->quantity;
    }

    // A write may take its arguments from the preceding reply of this mutation.
    *cart = next;
    *reply = (Result){.count = 2};
    ShopCartView *out = &reply->cart;
    integer_text(out->id, next.serial);
    out->currency = next.currency;
    out->count = next.count;
    for (int i = 0; i < next.count; ++i)
        shop_line(&out->line[i], &next.lines[i], cents[i]);
    out->fields[1] = store_str("checkoutUrl", "");
    out->fields[2] = store_num("totalQuantity", quantity);
    decimal_fixed(out->cost.amount, subtotal, 2, true);
    return true;
}

static void shop_cart_write(ShopCart *cart, Result *reply, const Json *variables, bool update) {
    if (!shop_cart_apply(cart, reply, variables, update))
        *reply = (Result){.failed = 1, .message = "Invalid cart request."};
}
static void shop_render(ShopPages *pages,const char *query,const char *sort_key,bool reverse,const Json *home,
                        const char *collection_handle,double collection_size,int collection_limit,bool collection_enabled,
                        double search_size,int search_limit,bool search_enabled) {
    shop_at=shop_used=0;
    shop_version=shop_version==2147483647?1:shop_version+1;
    shop_grid(pages,home,collection_handle,sort_key,reverse,collection_size,collection_limit,collection_enabled);
    shop_lookup(pages+1,query,search_size,search_limit,search_enabled);
}
static void shop_init(const ShopReply *inputs) {
    // Reserve only the bytes and JSON cells used by the bundled replies.
    static char bytes[EX_SHOP_DATA_BYTES];
    static Json values[EX_SHOP_DATA_VALUES];
    int offset = 0, used = 0, count = 0;
    shop_catalog_collection = NULL;
    for (int i = 0; i < 1 + EX_SHOP_PAGES + EX_SHOP_PRODUCTS; ++i) {
        const ShopReply *r = &inputs[i];
        const Json *root = json_read_into(bytes + offset, r->length + 1, values + used, r->values,
                                         r->bytes, r->length);
        const Json *data = json_member(root, "data");
        if (!data) {
            overflow = 1;
            return;
        }
        offset += r->length + 1;
        used += r->values;
        if (!i) {
            shop_catalog_home = data;
        } else if (i <= EX_SHOP_PAGES) {
            const Json *collection = json_member(data, "collection");
            if (!shop_catalog_collection) shop_catalog_collection = collection;
            const Json *rows = shop_nodes(collection, "products");
            for (const Json *row = rows ? rows->first : NULL; row; row = row->next) {
                if (count == SHOP_ITEMS) {
                    overflow = 1;
                    return;
                }
                shop_items[count++] = row;
            }
        } else {
            shop_details[i - 1 - EX_SHOP_PAGES] = data;
        }
    }
    // Keep page order in search, followed by featured products absent from the grid.
    shop_collection_size = count;
    const Json *best = shop_nodes(shop_catalog_home, "products");
    for (const Json *row = best ? best->first : NULL; row; row = row->next) {
        const char *id = field_text(row, "id");
        int j = 0;
        while (j < count && !equal(field_text(shop_items[j], "id"), id)) ++j;
        if (j == count && count < SHOP_ITEMS) shop_items[count++] = row;
    }
    shop_item_count = count;
}
#undef SHOP_OBJECT
#endif

// Offline repository for the sample's invented shop.example endpoint.
// The catalog and both detailed product responses are read-only. Only
// line quantities, pagination and the current selection change locally.
#ifdef EX_SHOP
enum { SHOP_ITEMS=85, SHOP_WINDOW=24, SHOP_VARIANTS=4 };
static const Json *shop_home,*shop_collection,*shop_search,*shop_product,*shop_selected,*shop_cart;
static const Json *shop_records[8],*shop_items[SHOP_ITEMS];
static int shop_version, shop_page, shop_visit, shop_variant, shop_offset[2], shop_quantity_by_id[SHOP_VARIANTS];
static char shop_filter[CAP],shop_sort[CAP],shop_category[CAP];
static Json shop_cells[4608];
static char shop_bytes[65536];
static int shop_used,shop_at;
static const char *field_text(const Json *row,const char *key) {
    return json_text(json_member(row,key));
}
static const Json *shop_nodes(const Json *row,const char *key) {
    return json_member(json_member(row,key),"nodes");
}
static void shop_normalize(char *out,const char *value) {
    trim(out,value);
    for(char *q=out;*q;++q)if(*q>='a' && *q<='z')*q-=32;
}
static const char *shop_copy(const char *s) {
    if(shop_at>=(int)sizeof shop_bytes){overflow=1;return "";}
    int n=shop_at;
    shop_at=append_text(shop_bytes,sizeof shop_bytes,n,s)+1;
    return shop_bytes+n;
}
static Json *shop_reserve(int count) {
    if(count<0 || shop_used+count>(int)(sizeof shop_cells/sizeof shop_cells[0])) {
        static Json fallback[SHOP_ITEMS+1];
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
static const Json *shop_store(Json value) {
    Json *out=shop_reserve(1);
    *out=value;
    return out;
}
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
static const char *shop_money(int cents) {
    char dollars[24]="$";
    integer_text(dollars+1,cents/100);
    int n=units(dollars);
    dollars[n++]='.';dollars[n++]='0'+cents/10%10;dollars[n++]='0'+cents%10;dollars[n]=0;
    return shop_copy(dollars);
}
static Json shop_card(const Json *row,int index) {
    int price=card_price(row,"priceRange"), compare=card_price(row,"compareAtPriceRange");
    return SHOP_OBJECT(store_str("id",field_text(row,"id")),store_str("handle",field_text(row,"handle")),
        store_str("title",field_text(row,"title")),store_num("index",index),
        store_str("image",field_text(json_member(row,"featuredImage"),"url")),
        store_str("price",shop_money(price)),store_str("compare",compare>price?shop_money(compare):""));
}
static Json shop_cards(const char *key,const Json *list) {
    int n=json_count(list);
    if(n>10){overflow=1;n=0;}
    Json *cards=shop_reserve(n);
    for(int j=0;j<n;++j)cards[j]=shop_card(json_item(list,j),j);
    return shop_list(key,cards,n);
}
static const char *shop_title(const Json *xs,const char *handle) {
    for(const Json *v=xs?xs->first:NULL;v;v=v->next)
        if(equal(field_text(v,"handle"),handle))return field_text(v,"title");
    return "";
}
static void shop_front(const Json *home) {
    const Json *collections=shop_nodes(home,"collections");
    int n=json_count(collections);
    if(n>EX_SHOP_COLLECTIONS){overflow=1;n=0;}
    Json *rows=shop_reserve(n);
    for(int j=0;j<n;++j) {
        const Json *v=json_item(collections,j);
        const char *img=field_text(json_member(v,"image"),"url");
        rows[j]=SHOP_OBJECT(store_str("id",field_text(v,"id")),store_str("title",field_text(v,"title")),
            store_str("handle",field_text(v,"handle")),store_str("image",img),store_str("banner",img));
    }
    shop_home=shop_store(SHOP_OBJECT(store_num("loaded",n>0),shop_list("collections",rows,n),
                                   shop_cards("best",shop_nodes(home,"products"))));
}
static void shop_next(int which) {
    if(shop_offset[which]<SHOP_ITEMS)shop_offset[which]+=SHOP_WINDOW;
}
static void shop_grid(const char *handle,const char *sort) {
    const Json *rows[SHOP_ITEMS],*info=json_member(shop_records[1],"collection");
    if(!equal(shop_sort,sort) || (*handle && !equal(shop_category,handle))) {
        if(*handle)copy_text(shop_category,handle);
        copy_text(shop_sort,sort);
        shop_offset[0]=SHOP_WINDOW;
    }
    bool asc=equal(sort,"price-asc"), desc=equal(sort,"price-desc");
    for(int i=0;i<SHOP_ITEMS-1;++i) {
        const Json *item=shop_items[i+1];
        int j=i,key=card_price(item,"priceRange");
        while(j>0 && (asc || desc)) {
            int prev=card_price(rows[j-1],"priceRange");
            if(asc?prev<=key:prev>=key)break;
            rows[j]=rows[j-1];--j;
        }
        rows[j]=item;
    }
    int n=shop_offset[0]<SHOP_ITEMS-1?shop_offset[0]:SHOP_ITEMS-1;
    Json *pairs=shop_reserve((n+1)/2);
    for(int i=0;i<n;i+=2) {
        Json *cards=shop_reserve(2);
        cards[0]=shop_card(rows[i],i);
        if(i+1<n)cards[1]=shop_card(rows[i+1],i+1);
        pairs[i/2]=SHOP_OBJECT(store_str("key",field_text(rows[i],"id")),
                               store_str("kind","cards"),shop_list("cards",cards,i+1<n?2:1));
    }
    const char *title=shop_title(json_member(shop_home,"collections"),shop_category);
    shop_collection=shop_store(SHOP_OBJECT(store_str("key",shop_category),store_num("loaded",1),
        store_str("title",*title?title:field_text(info,"title")),store_str("description",field_text(info,"description")),
        store_num("hasNext",n<SHOP_ITEMS-1),shop_list("rows",pairs,(n+1)/2)));
}
static void shop_lookup(const char *query) {
    if(!equal(shop_filter,query)) {
        copy_text(shop_filter,query);
        shop_offset[1]=SHOP_WINDOW;
    }
    shop_search=NULL;
    if(!*query)return;
    char term[CAP],title[CAP];
    lower_text(term,query);
    int total=0,n=0;
    Json *rows=shop_reserve(SHOP_ITEMS);
    for(int i=0;i<SHOP_ITEMS;++i) {
        const Json *item=shop_items[(i+1)%SHOP_ITEMS];
        if(!search(lower_text(title,field_text(item,"title")),term,0) &&
           !(equal(term,"jkt-12") && i==0))continue;
        ++total;
        if(n>=shop_offset[1])continue;
        Json card=shop_card(item,n);
        rows[n++]=SHOP_OBJECT(store_str("key",field_text(item,"id")),store_str("kind","card"),nested_object("card",&card));
    }
    shop_search=shop_store(SHOP_OBJECT(store_str("query",query),store_num("loaded",1),
        store_num("total",total),store_num("hasNext",n<total),shop_list("results",rows,n)));
}
static const Json *shop_source_product(int product) {
    return json_member(shop_records[5+product],"product");
}
static const Json *shop_source_variant(int id) {
    return json_item(shop_nodes(shop_source_product(id/2),"variants"),id%2);
}
static const char *shop_option(const Json *variant,const char *name) {
    const Json *opts=json_member(variant,"options");
    for(const Json *v=opts?opts->first:NULL;v;v=v->next)
        if(equal(field_text(v,"name"),name))return field_text(v,"value");
    return "";
}
static void shop_choose(const char *name,const char *value) {
    const Json *vs=json_member(shop_product,"variants");
    for(int i=0;i<json_count(vs);++i)
        if(equal(shop_option(json_item(vs,i),name),value)) {shop_variant=i;return;}
}
static void shop_detail(const Visit *visit,const char *handle) {
    int k=0;
    while(k<2 && !equal(handle,field_text(shop_source_product(k),"handle")))++k;
    const Json *detail=shop_source_product(k);
    if(shop_visit!=visit->id) {
        shop_visit=visit->id;
        shop_page=0;
        shop_variant=0;
        if(detail && !json_num(json_member(shop_source_variant(2*k),"availableForSale")))shop_variant=1;
    }
    const Json *images=shop_nodes(detail,"images");
    Json *urls=shop_reserve(3), *options=shop_reserve(1), *variants=shop_reserve(2);
    if(json_count(images)>3){overflow=1;return;}
    for(int j=0;j<json_count(images);++j)urls[j]=store_str(NULL,field_text(json_item(images,j),"url"));
    if(detail) {
        const Json *opt=json_item(json_member(detail,"options"),0);
        const Json *values=json_member(opt,"optionValues");
        Json *names=shop_reserve(2);
        for(int j=0;j<2;++j) {
            names[j]=store_str(NULL,field_text(json_item(values,j),"name"));
            const Json *v=shop_source_variant(k*2+j);
            const int price=shop_price(json_member(v,"price")),old=shop_price(json_member(v,"compareAtPrice"));
            variants[j]=SHOP_OBJECT(store_str("id",field_text(v,"id")),store_str("title",field_text(v,"title")),
                store_num("available",json_num(json_member(v,"availableForSale"))),
                nested_object("options",json_member(v,"selectedOptions")),
                store_str("price",shop_money(price)),store_str("compare",old>price?shop_money(old):""));
        }
        *options=SHOP_OBJECT(store_str("name",field_text(opt,"name")),shop_list("values",names,2));
    }
    shop_selected=detail?variants+shop_variant:NULL;
    shop_product=shop_store(SHOP_OBJECT(store_str("status",detail?"ok":"missing"),
        store_str("title",field_text(detail,"title")),store_str("description",field_text(detail,"description")),
        shop_list("images",urls,json_count(images)),shop_list("options",options,detail?1:0),
        shop_list("variants",variants,detail?2:0),
        shop_cards("recs",json_member(shop_records[k+5],"productRecommendations"))));
}
static void shop_add(const char *id) {
    for(int i=0;i<SHOP_VARIANTS;++i)if(equal(id,field_text(shop_source_variant(i),"id")) &&
        shop_quantity_by_id[i]<99)++shop_quantity_by_id[i];
}
static void shop_quantity(const char *id,int n) {
    for(int i=0;i<SHOP_VARIANTS;++i)
        if(equal(id,field_text(shop_source_variant(i),"id")) && n>=0 && n<=99)shop_quantity_by_id[i]=n;
}
static void shop_basket(void) {
    int count=0,subtotal=0,qty=0;
    Json *rows=shop_reserve(SHOP_VARIANTS);
    for(int k=0;k<SHOP_VARIANTS;++k) {
        int n=shop_quantity_by_id[k];
        if(n==0)continue;
        const Json *item=shop_source_product(k/2),*v=shop_source_variant(k);
        int price=shop_price(json_member(v,"price"));
        if(price>1000000){overflow=1;return;}
        subtotal+=n*price;qty+=n;
        rows[count]=SHOP_OBJECT(store_num("index",count),store_num("quantity",n),store_str("total",shop_money(n*price)),
            store_str("id",field_text(v,"id")),store_str("title",field_text(item,"title")),
            store_str("variant",field_text(v,"title")),store_str("image",field_text(json_item(shop_nodes(item,"images"),0),"url")));
        ++count;
    }
    shop_cart=shop_store(SHOP_OBJECT(store_str("id",qty?"basket-01":""),store_str("checkoutUrl",""),
                  store_num("totalQuantity",qty),store_str("subtotal",shop_money(subtotal)),shop_list("lines",rows,count)));
}
static void shop_render(const Visit *visit,const char *query,const char *sort,const Json *home) {
    static char handle[CAP];
    nav_param(handle,visit,"handle",true);
    shop_at=shop_used=0;
    shop_version=shop_version==2147483647?1:shop_version+1;
    shop_front(home);
    shop_grid(equal(visit->name,"collection")?handle:"",sort);
    shop_lookup(query);
    shop_detail(visit,equal(visit->name,"product")?handle:"");
    shop_basket();
}
static void shop_init(const char *const *data) {
    static Document docs[8];
    for(int i=0;i<8;++i) {
        int n=0;
        while(data[i][n])++n;
        shop_records[i]=json_member(json_read(&docs[i],data[i],n),"data");
        if(!shop_records[i]){overflow=1;return;}
    }
    int count=0;
    shop_items[count++]=json_item(shop_nodes(shop_records[0],"products"),0);
    for(int i=1;i<=4;++i) {
        const Json *list=shop_nodes(json_member(shop_records[i],"collection"),"products");
        for(const Json *v=list?list->first:NULL;v;v=v->next) {
            if(count>=SHOP_ITEMS) {overflow=1;return;}
            shop_items[count++]=v;
        }
    }
    if(count!=SHOP_ITEMS)overflow=1;
    for(int i=0;i<SHOP_VARIANTS;++i)shop_quantity_by_id[i]=0;
    shop_visit=shop_variant=shop_page=0;
    shop_offset[0]=shop_offset[1]=SHOP_WINDOW;
    shop_filter[0]=shop_category[0]=shop_sort[0]=0;
}
#undef SHOP_OBJECT
#endif

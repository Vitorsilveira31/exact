// A template owns a contiguous slice of the static node table. The host
// can build the entire eager list or only the rows in the visible range.
// Binding doesn't run actions, start resources or touch sibling lists.
int ex_text_fragments(int i) {
#ifdef EX_TEXT_FRAGMENTS
    return valid(i) && text_fragments[i];
#else
    (void)i;
    return 0;
#endif
}
#ifdef EX_LISTS
int ex_list_end(int i) { return valid(i) ? template_end[i] : 0; }
static RecordWindow *window_at(int i) {
    if (ex_list_end(i))
        for (int j = 0; j < EX_LISTS; ++j)
            if (windows[j].node == i) return &windows[j];
    return NULL;
}
int ex_list_count(int i) {
    RecordWindow *w = window_at(i);
    return w ? json_count(w->list) : 0;
}
int ex_list_bind(int i, int row) {
    RecordWindow *w = window_at(i);
    if (!w || row < -1 || row >= json_count(w->list)) return 0;
    card_at(w, row);
    render_rows(i + 1, template_end[i]);
    if (!overflow) return 1;
    overflow = 0;
    card_at(w, -1);
    render_rows(i + 1, template_end[i]);
    return 0;
}
static int style_pixels(int i, const char *key) {
    const char *s = property(i, key);
    int px = 0;
    while (*s >= '0' && *s <= '9' && px < 4096)
        px = px * 10 + *s++ - '0';
    return equal(s, "px") ? px : 0;
}
// This projection has fixed border-box siblings on both axes. Access
// their computed dimensions so an edit to the Contract can change sizes.
static int row_extent(int i) {
    int root = i + 1;
    if (equal(property(i, "overflow-x"), "scroll"))
        return ex_width(root) + style_pixels(root, "margin-right");
    if (ex_height(root)) return ex_height(root);
    int px = ex_padding_top(root) + style_pixels(root, "padding-bottom") +
             style_pixels(root, "border-bottom-width");
    for (int j = root + 1; j < ex_list_end(i); ++j)
        if (ex_visible(j) && ex_parent(j) == root) px += ex_height(j);
    return px;
}
int ex_list_offset(int i, int row) {
    RecordWindow *w = window_at(i);
    if (!w || row < 0 || row > json_count(w->list)) return -1;
    if (!row) return 0;
    if (w->period == -6 || w->period == -4) {
        const char *s=property(i,"estimated-item-height");
        int px=0;
        while (*s>='0' && *s<='9' && px<=4096) px=px*10+*s++-'0';
        if ((!*s || equal(s,"px")) && px>0 && px<=4096) return row*px;
    }
    if (w->period == -6) return row*(ex_height(i+1)>0 && ex_height(i+1)<=4096?ex_height(i+1):96);
    if (w->period == -5) {
        int height=ex_height(i+1);
        if(!height)height=style_pixels(i+1,"min-height");
        return row*(height>0 && height<=4096?height:24);
    }
#ifdef EX_SHOP
    if (w->period == -4)return row*(equal(ex_id(i),"product-grid")?330:101);
#endif
    if (w->period == -4) return row * (ex_height(i+1)>0?ex_height(i+1):96);
    if (w->period == -3) return row*76;
    if (w->period == -2) return row*28;
    if (w->period < 0) return row*96; // Estimate until the host measures wrapped text.
    // The input widths repeat after five cards. Both classifications
    // of feed posts repeat after lcm(5,7) posts. Cache a single period.
    int period = w->period;
    if (period > json_count(w->list)) period = json_count(w->list);
    if (!w->measured) {
        int saved[EX_LISTS];
        for (int k = 0; k < EX_LISTS; ++k)
            saved[k] = windows[k].row;
        w->prefix[0] = 0;
        bool ok = true;
        for (int j = 0; j < period; ++j) {
            if (!ex_list_bind(i, j)) {
                ok = false;
                break;
            }
            w->prefix[j + 1] = w->prefix[j] + row_extent(i);
        }
        for (int k = 0; k < EX_LISTS; ++k) {
            int node = windows[k].node;
            if (node >= i && node < template_end[i] && (node == i || saved[k] >= 0))
                if (!ex_list_bind(node, saved[k])) ok = false;
        }
        if (!ok) return -1;
        w->measured = 1;
    }
    long long px = (long long)w->prefix[period] * (row / period) + w->prefix[row % period];
    return px <= 2147483647 ? (int)px : -1;
}
#else
int ex_list_end(int i) {
    (void)i;
    return 0;
}
int ex_list_count(int i) {
    (void)i;
    return 0;
}
int ex_list_bind(int i, int row) {
    (void)i;
    (void)row;
    return 0;
}
int ex_list_offset(int i, int row) {
    (void)i;
    (void)row;
    return -1;
}
#endif

int ex_list_version(int i) {
#ifdef EX_LISTS
#ifdef EX_ORIGIN
    if (i == EX_ORIGIN_LIST && window_at(i)) return origin_revision;
#endif
#ifdef EX_SHOP
    if(window_at(i))return shop_version;
#endif
#ifdef EX_SHEET
    if(window_at(i))return sheet_revision;
#endif
#ifdef EX_FILES
    if(window_at(i))return files_revision;
#endif
#ifdef EX_FIELDBOOK
    if(window_at(i))return book_rows_version;
#endif
#ifdef EX_PLAYER
    if(window_at(i))return playlist_version;
#endif
#ifdef EX_CHAT_HISTORY
    if (window_at(i)) return document_revision;
#endif
#ifdef EX_LIVE_LIST
    if(window_at(i))return live_page.version;
#endif
#ifdef EX_HISTORY
    RecordWindow *w=window_at(i);
    if(w && w->period==-1) return transcript.version;
#endif
#endif
    return ex_list_count(i);
}
const char *ex_list_key(int i,int row){
    static char key[24];
    if(row<0 || row>=ex_list_count(i)) return "";
#ifdef EX_LISTS
#ifdef EX_ORIGIN
    if (i == EX_ORIGIN_LIST) return origin_key(json_item(window_at(i)->list,row));
#endif
#ifdef EX_SHOP
    return json_text(json_member(json_item(window_at(i)->list,row),"key"));
#endif
#ifdef EX_SHARED
    return album[row].id;
#endif
#ifdef EX_LIVE_LIST
    return live_page.ids[row];
#endif
#ifdef EX_HISTORY
    RecordWindow *w=window_at(i);
    if(w && w->period==-1) return history_key(key,row);
#endif
#ifdef EX_CHAT_HISTORY
    RecordWindow *window=window_at(i);
    if (window && window->period==-4)
        return integer_text(key,(int)json_num(json_member(json_item(window->list,row),"number")));
#endif
#ifdef EX_FILES
    RecordWindow *w=window_at(i);
    if(w && w->period==-4)return json_text(json_member(json_item(w->list,row),"id"));
#endif
#ifdef EX_PLAYER
    if(window_at(i))return json_text(json_member(json_item(window_at(i)->list,row),"id"));
#endif
#ifdef EX_FIELDBOOK
    if(window_at(i))return integer_text(key,(int)json_num(json_member(json_item(window_at(i)->list,row),"id")));
#endif
#endif
    return integer_text(key,row);
}
int ex_scroll(int i,double x,double y){
#ifdef EX_LIVE_SCROLL
    if(!ex_visible(i) || !ex_list_end(i))return 0;
#elif defined(EX_REFLOW_SCROLL)
    if(!ex_visible(i) || !equal(ex_tag(i),"scroll") || !(y>=0 && y<1e8))return 0;
#endif
#ifdef EX_NATIVE_SCROLL
    if (!ex_visible(i) || !(ex_event_mask(i)&EX_SCROLL_EVENT)) return 0;
#endif
#if defined(EX_WEB_SCROLL) || defined(EX_NATIVE_SCROLL)
    if (!ex_visible(i) || !(x>=-1e8 && x<=1e8 && y>=-1e8 && y<=1e8)) return 0;
#endif
#if defined(EX_LIVE_SCROLL) || defined(EX_REFLOW_SCROLL) || defined(EX_WEB_SCROLL) || defined(EX_NATIVE_SCROLL)
    pending=model;scroll_action(i,x,y);return commit();
#else
    (void)i;(void)x;(void)y;return 0;
#endif
}

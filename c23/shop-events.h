int ex_shop_more(int list) {
#if defined(EX_SHOP) && defined(EX_LISTS)
    const ShopPages *pages = model.shop_pages;
    if (!window_at(list) || !ex_visible(list) || !(pages[0].more || pages[1].more)) return 0;
    int before[] = {pages[0].count, pages[1].count};
    if (!ex_event(list, EX_REACHEND, "")) return 0;
    return pages[0].count > before[0] || pages[1].count > before[1];
#else
    (void)list;return 0;
#endif
}
int ex_shop_scroll(int node, double x, double width) {
#ifdef EX_SHOP
    if (overflow || !ex_visible(node) || ex_disabled(node) || !(ex_event_mask(node) & EX_SCROLL_EVENT)) return 0;
    if (!(width > 0 && width <= DBL_MAX && x >= 0 && x <= DBL_MAX)) return 0;
    pending = model;
    // A rejected numeric write needs the regular rollback in commit().
    if (!shop_scroll_page(x, width) && !overflow) return 0;
    return commit();
#else
    (void)node;(void)x;(void)width;return 0;
#endif
}

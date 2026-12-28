// Match the page language used by the strings table. A manifest override
// applies only to the base table, including the case of no catalog.
static const char *page_language(void) {
#ifdef EX_PAGE_LANG
#ifdef EX_LANGUAGES
    if (language_index) return ex_language_tag();
#endif
    return EX_PAGE_LANG;
#elif defined(EX_LANGUAGES)
    return ex_language_tag();
#else
    return "en";
#endif
}

// A present but empty lang explicitly stops inheritance.
static const char *element_attribute(int node,const char *key) {
    for (int j=0;j<ex_style_count(node);++j)
        if (equal(ex_style_key(node,j),key)) return ex_style_value(node,j);
    return NULL;
}

static bool language_target(int node) {
    // A closed dialog and a display:none subtree retain their elements.
    // An inactive branch also has reserved slots but cannot answer.
    if (ex_visible(node)) return true;
    int parent;
    while ((parent=ex_parent(node))>=0 && !ex_visible(parent)) node=parent;
    const char *display=element_attribute(node,"display");
    return (display && equal(display,"none")) || equal(ex_tag(node),"dialog");
}

[[maybe_unused]] static const char *element_lang(const char *id) {
    int target=-1;
    for (int i=0;*id && i<ex_count();++i) {
        if (!equal(ex_dom_id(i),id) || !language_target(i)) continue;
        if (target>=0) return page_language();
        target=i;
    }
    for (int i=target;i>=0;i=ex_parent(i)) {
        const char *lang=element_attribute(i,"lang");
        if (lang) return lang;
    }
    return page_language();
}

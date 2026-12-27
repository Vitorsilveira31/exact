// A node can override the OS color scheme and any named app axis.
// Look up each independently, taking the innermost applicable pin.
int ex_style_count(int i) { return valid(i) ? nodes[i].style_count : 0; }
const char *ex_style_key(int i, int j) {
    return j >= 0 && j < ex_style_count(i) ? nodes[i].styles[j].key : "";
}
const char *ex_style_value(int i, int j) {
    return j >= 0 && j < ex_style_count(i) ? nodes[i].styles[j].value : "";
}
static const char *property(int i, const char *key) {
    for (int j = 0; j < ex_style_count(i); ++j)
        if (equal(ex_style_key(i, j), key)) return ex_style_value(i, j);
    return "";
}
int ex_dark(int i, int dark) {
    for (; valid(i); i = ex_parent(i)) {
        const char *scheme = property(i, "color-scheme");
        if (equal(scheme, "light")) return 0;
        if (equal(scheme, "dark")) return 1;
    }
    return !!dark;
}
#ifdef EX_OVERRIDES
static bool mode_matches(int i, int dark, const Override *v) {
    ThemeAxis a = axes[v->axis];
    if (a.scheme != -1 && a.scheme != dark) return false;
    for (; valid(i); i = ex_parent(i)) {
        const char *p = property(i, "-exact-mode");
        while (*p) {
            while (*p == ' ' || *p == ',')
                ++p;
            const char *axis = a.name;
            while (*axis && *p == *axis) {
                ++axis;
                ++p;
            }
            if (!*axis && *p == '=') {
                ++p;
                const char *word = v->variant;
                while (*word && *word == *p) {
                    ++word;
                    ++p;
                }
                return !*word && (!*p || *p == ' ' || *p == ',');
            }
            while (*p && *p != ' ' && *p != ',')
                ++p;
        }
    }
    const char *mode = model.modes[v->axis];
    return equal(mode ? mode : a.initial, v->variant);
}
#endif
#ifdef EX_TOKENS
int ex_token_count(void) { return EX_TOKENS; }
const char *ex_token_name(int j) { return j >= 0 && j < EX_TOKENS ? tokens[j].name : ""; }
static const char *token_raw(int i, int j, int dark) {
    if (!valid(i) || j < 0 || j >= EX_TOKENS) return "";
    dark = ex_dark(i, dark);
#ifdef EX_OVERRIDES
    for (int k = EX_OVERRIDES - 1; k >= 0; --k) {
        const Override *v = &overrides[k];
        if (j == v->token && mode_matches(i, dark, v)) return dark ? v->dark : v->light;
    }
#endif
    return dark ? tokens[j].dark : tokens[j].light;
}
static const char *resolve_token(int i, int j, int dark, int *leaf) {
    for (int depth=0; depth<EX_TOKENS; ++depth) {
        const char *value=token_raw(i,j,dark);
        int ref=0;
        while (ref<EX_TOKENS && !equal(tokens[ref].name,value)) ++ref;
        if (ref==EX_TOKENS) {
            if (leaf) *leaf = j;
            return value;
        }
        j=ref;
    }
    return ""; // cycle
}
const char *ex_token_value(int i, int j, int dark) {
    return resolve_token(i, j, dark, NULL);
}
#else
int ex_token_count(void) { return 0; }
const char *ex_token_name(int j) {
    (void)j;
    return "";
}
const char *ex_token_value(int i, int j, int dark) {
    (void)i;
    (void)j;
    (void)dark;
    return "";
}
#endif
// A dial set to inherit is distinct from an authored token whose value
// happens to be the platform fallback (e.g. 0px).
int ex_inherited_dial(int i, const char *name, int dark) {
#ifdef EX_DIALS
    if (!valid(i) || !name || !*name) return 0;
    for (int j = 0; j < EX_TOKENS; ++j) {
        if (!equal(name, tokens[j].name)) continue;
        int leaf = -1;
        resolve_token(i, j, dark, &leaf);
        return leaf >= 0 && inherited_dial[leaf];
    }
#else
    (void)i;
    (void)name;
    (void)dark;
#endif
    return 0;
}

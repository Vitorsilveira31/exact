// engine/core-plan/src/inspection/census.rs
#include "../core-plan.h"

// The sinks of a census: where an admission site and a counted key go.
struct census_out {
    void (*site)(void *context, struct admission_site, struct slice);
    void *site_context;
    void (*record)(void *context, struct slice, size_t);
    void *record_context;
};

static void census_rec(const struct census_out *out, struct slice key, size_t n) {
    out->record(out->record_context, key, n);
}

// The clipboard check of a census, with the state its closure reads and writes.
struct census_clipboard {
    const struct plan *p;
    struct core_plan_links links;
    enum admission_host host;
    bool preview;
    bool writer;
    struct bool_option required;
};

static bool census_admits_clipboard(struct census_clipboard *c, struct clipboard_site site) {
    return (c->preview || admission_host_supports_clipboard(c->host)) && c->links.clipboard
           && c->links.clipboard(c->p, site, c->writer, &c->required);
}

// Whether a theme row is decided at run time: by a mode, a colour, a family or a fixed style.
static bool census_theme_contextual(const struct plan *p, const struct theme_link *theme, bool scale,
                                    const struct theme_row *r) {
    if (modes_follows(p, r))
    // A product opens the plan that its build has checked.
#if EXACT_CORE_PRODUCT
        return false;
#else
        return modes_tint(p, r).some;
#endif
    struct slice name = plan_str(p, r->name);
    return r->slices.len != 0
           || (!theme->colour(p, name).some
               && (plan_str(p, r->role).length != 0
                   || (!theme_family(p, name).some && !theme_fixed_style(p, r, scale).some)));
}

// The catalogue visits of the census. A sequence is not counted when the theme is contextual.
struct census_skip {
    const struct census_out *out;
    bool contextual;
};

static bool census_skip_sequence(const struct census_skip *s, struct slice key) {
    return s->contextual && slice_starts(key, TEXT("sequences."));
}

static void census_header_visit(void *context, struct slice key) {
    struct census_skip *s = context;
    census_rec(s->out, key, census_skip_sequence(s, key) ? 0 : 1);
}

static void census_features_visit(void *context, struct slice prefix, struct slice value) {
    struct census_skip *s = context;
    if (!census_skip_sequence(s, prefix))
        census_rec(s->out, catalog_qualified(prefix, value), 1);
}

// The features of one module row.
struct census_module {
    struct census_clipboard *clipboard;
    const struct plan *p;
    const struct modules_row *row;
    const struct census_out *out;
};

static void census_module_visit(void *context, struct slice prefix, struct slice value) {
    struct census_module *m = context;
    if (slice_is(prefix, "modules.send")
        && census_admits_clipboard(m->clipboard,
                                   (struct clipboard_site){CLIPBOARD_SITE_MODULE, .module = m->row}))
        return;
    struct slice key = catalog_qualified(prefix, value);
    struct str_id source = m->p->sources.at[m->row->source].name;
    m->out->site(m->out->site_context,
                 (struct admission_site){ADMISSION_SITE_MODULE_SOURCE, .module_source = source}, key);
    census_rec(m->out, key, 1);
}

// The bodies of the plan: a body that is a single scalar is counted by its opcode.
struct census_bodies {
    bool keep_codes;
    bool pooled;
    struct code_bytes_reader code_at;
    size_t *opcodes;
    struct key_table_size *code_counts;
};

static struct u8_list census_code_at(const struct code_bytes_reader *code_at, struct plan_code code) {
    return code_at->call(code_at->context, code);
}

static void census_body_visit(void *context, struct plan_code body) {
    struct census_bodies *b = context;
    if (!b->keep_codes && b->pooled) {
        struct u8_list bytes = census_code_at(&b->code_at, body);
        if (code_scan_scalar(bytes).some) {
            b->opcodes[bytes.at[0]] += 1;
            b->opcodes[OPCODE_RETURN] += 1;
            return;
        }
    }
    key_table_size_bump_pair(b->code_counts, body.offset, body.len);
}

// The instructions of one walk, with the count of the body they belong to.
struct census_walk {
    const struct plan *p;
    const struct census_out *out;
    struct census_clipboard *clipboard;
    enum admission_host host;
    bool controls;
    bool uikit;
    bool one_way_url;
    struct bool_option export;
    struct u32_set mutation_slots;
    const struct sources *sources;
    struct core_plan_links links;
    size_t *opcodes;
    size_t *calls;
    size_t count;
};

static void census_command(struct census_walk *w, struct bytecode_instruction i) {
    struct slice name = plan_str(w->p, (struct str_id){(uint32_t)i.args.at[0]});
    uint64_t arity = i.args.at[1];
    size_t count = w->count;
    const struct census_out *out = w->out;
    bool copy = arity == 1
                && census_admits_clipboard(w->clipboard,
                                           (struct clipboard_site){CLIPBOARD_SITE_COMMAND, .command = name});
    if (copy && (!w->clipboard->writer || w->controls)) {
        // An unreachable write needs no host command.
    } else if (copy) {
        census_rec(out, TEXT("command.copyText"), count);
    } else if (w->controls && !slice_equal(name, ROOT_FONT_COMMAND)) {
    } else if (admission_host_is_text_export(w->host, w->p, name, arity)) {
        if (admission_host_counts_text_export(w->host, w->p, &w->export))
            census_rec(out, TEXT("command.saveFile.text"), count);
    } else if (slice_is(name, "scrollBy") && arity == 2) {
        census_rec(out, TEXT("command.scrollBy.page"), count);
    } else if (slice_is(name, "requestFullscreen") && arity == 0) {
        census_rec(out, TEXT("command.requestFullscreen.window"), count);
    } else if (slice_is(name, "openURL") && arity == 2 && w->one_way_url) {
        census_rec(out, TEXT("command.openURL.reply"), count);
    } else if (slice_is(name, "setSelectionRange") && arity == 4 && w->uikit) {
        census_rec(out, TEXT("command.setSelectionRange.direction"), count);
    } else if (slice_starts(name, REVEAL_THEN)) {
        census_rec(out, TEXT("command.scrollIntoView.then"), count);
    } else if (slice_starts(name, SELECTION_THEN)) {
        census_rec(out, TEXT("command.setSelectionRange.then"), count);
    } else if (slice_starts(name, MOTION_THEN)) {
        census_rec(out, TEXT("command.motion.then"), count);
    } else {
        census_rec(out, format("command.{}", name), count);
    }
}

static void census_instruction(void *context, struct bytecode_instruction i) {
    struct census_walk *w = context;
    size_t count = w->count;
    w->opcodes[i.op] += count;
    if (i.op == OPCODE_CALL)
        w->calls[i.args.at[0]] += count;
    if (i.op == OPCODE_COMMAND)
        census_command(w, i);
    if (i.op == OPCODE_STORE_SLOT && u32_set_has(w->mutation_slots, (uint32_t)i.args.at[0]))
        census_rec(w->out, TEXT("mutations.assigned"), count);
    if (i.op == OPCODE_SEND)
        resources_send(w->p, w->links, w->sources, &i, count, w->out->site, w->out->site_context,
                       w->out->record, w->out->record_context);
}

// census.rs:10-186
// Returns how often the plan uses each body of code. `pooled` says that `code_at` reads from
// one block and does not copy.
struct key_table_size census_count(const struct plan *p, struct core_plan_links links,
                                   enum admission_host host, struct code_scan *scan,
                                   struct bool_code_bytes_reader_pair arg4,
                                   void (*site)(void *context, struct admission_site, struct slice),
                                   void *site_context, void (*record)(void *context, struct slice, size_t),
                                   void *record_context) {
    struct census_out out = {site, site_context, record, record_context};
    bool preview = core_plan_links_preview(&links, host);
    bool controls = (links.property_mask & LINKS_CONTROLS) != 0;
    bool uikit = native_tables_uikit_scene(host, links.style_column);
    bool apple = uikit || host == ADMISSION_HOST_APP_KIT;
    struct sources sources = sources_new(p);
    if (!links.data && admission_support_needs_data(p))
        census_rec(&out, TEXT("resources.unlinked"), 1);
    resources_inspect(p, &links, host, site, site_context, record, record_context);
    struct u32_set mutation_slots = {};
    EACH (m, p->mutations)
        u32_set_add(&mutation_slots, m->slot);
    struct slice_size_pair_x82 sections = plan_section_counts(p);
    for (size_t i = 0; i < sizeof sections.at / sizeof sections.at[0]; i++) {
        if (theme_skips_table(links, sections.at[i].first))
            continue;
        census_rec(&out, sections.at[i].first, sections.at[i].second);
    }
    // A theme entry can change every node. Check even the rows no literal names.
    if (p->theme.count && links.theme.some) {
        struct theme_link theme = links.theme.value;
        if (!theme.contextual) {
            bool scale = admission_host_uikit_viewport(host, links.style_column);
            bool contextual = false;
            EACH (r, p->theme)
                if (census_theme_contextual(p, &theme, scale, r)) {
                    contextual = true;
                    break;
                }
            if (contextual)
                census_rec(&out, TEXT("theme.contextual"), 1);
        }
    } else if (p->theme.count) {
        census_rec(&out, TEXT("theme.unlinked"), 1);
    }
    struct census_skip skip = {&out, theme_contextual(links)};
    catalog_header(p, census_header_visit, &skip);
    catalog_features(p, census_features_visit, &skip);
    bool writer = (links.property_mask & CLIPBOARD_WRITER) != 0;
    struct census_clipboard clipboard = {p, links, host, preview, writer, {}};
    EACH (row, p->modules) {
        if (!row->live && slice_starts(plan_str(p, row->package), TEXT("local/")))
            continue;
        struct census_module module = {&clipboard, p, row, &out};
        catalog_module_features(p, row, census_module_visit, &module);
    }
    bool one_way_url = core_plan_url_opener(host, apple, preview);
    // Products check even scalar bodies against the evaluator they link.
    // Charge every reference when a body is shared.
    bool keep_codes = links.product.some && links.body.admits;
    size_t opcodes[OPCODE_WIRE_COUNT] = {};
    size_t *calls = allocate(STDLIB_ALL.count * sizeof *calls);
    struct key_table_size code_counts = key_table_size_new();
    struct census_bodies bodies = {keep_codes, arg4.first, arg4.second, opcodes, &code_counts};
    plan_each_step_body(p, census_body_visit, &bodies);
    struct census_walk walk = {p,  &out,           &clipboard, host,  controls, uikit, one_way_url,
                               {}, mutation_slots, &sources,   links, opcodes,  calls, 0};
    EACH (pair, key_table_size_iter_pairs(&code_counts)) {
        walk.count = pair->third;
        code_scan_walk(scan, census_code_at(&arg4.second, (struct plan_code){pair->first, pair->second}),
                       census_instruction, &walk);
    }
    EACH (op, OPCODE_ALL) {
        size_t n = opcodes[*op];
        if (n) {
            struct builder text = {};
            put(&text, TEXT("opcode."));
            opcode_debug(&text, *op);
            census_rec(&out, built(&text), n);
        }
    }
    for (uint32_t k = 0; k < STDLIB_ALL.count; k++) {
        if (calls[k])
            census_rec(&out, format("stdlib.{}", stdlib_name(STDLIB_ALL.at[k])), calls[k]);
    }
    if ((slice_is(p->surface, "terminal")
         && !(links.style_column.some && links.style_column.value == METRICS_COLUMN_TERMINAL))
        || !slice_in(p->surface, "", "gui", "terminal"))
        census_rec(&out, TEXT("surface.non-gui"), 1);
    // Custom font stacks and members (`plan.stacks`, `plan.stack_members`, `plan.families`,
    // `plan.faces`) are carried directly to hosts by stack ordinal (`LLP 1019`).
    resources_completions(p, &sources, controls, site, site_context, record, record_context);
    return code_counts;
}

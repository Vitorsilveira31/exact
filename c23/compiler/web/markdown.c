// web/src/markup.rs, markup_tree.rs and read_atoms.rs
#include "markdown.h"
#include "development.h"
#include "emit-expr.h"
#include "reader-layout.h"
#include "events.h"
#include "../core-link/theme-batch.h"

void web_markdown_css(struct builder *out, const struct web_page *page) {
    if (page->markdown_outside)
        put(out, TEXT("[data-exact-layout=m]>li::marker{font-variant-numeric:inherit;"
                      "color:color-mix(in srgb,currentColor 62%,transparent)}"));
    if (page->markdown_inside)
        put(out, TEXT("[data-exact-layout=i]{text-indent:-40px}"
                      "[data-exact-layout=i]::marker{content:none}"
                      "[data-exact-layout=i]>span:first-child{display:inline-block;text-align:end;"
                      "width:40px;white-space:pre;text-indent:0;opacity:.62}"
                      "[data-exact-layout=i]>span>[role=none]{display:inline list-item;"
                      "counter-increment:list-item 0;list-style-position:inside}"
                      "[data-exact-layout=i]>span>[role=none]::marker{font-variant-numeric:inherit}"));
}

void web_markdown_atoms_css(struct builder *out, const struct web_page *page) {
    if (page->markdown_atoms)
        put(out, TEXT("[data-exact-atom]{border-radius:1em;padding-inline:.35em;"
                      "background:color-mix(in srgb,currentColor 14%,transparent);"
                      "-webkit-box-decoration-break:clone;box-decoration-break:clone}"
                      "[data-exact-atom-press]{cursor:pointer}"));
}

bool web_atom_declarations(struct web_projection *context, uint32_t site, struct slice kinds,
                              struct slice *error) {
    const struct nodes_row *node = &context->plan->nodes.at[site];
    struct slice_option styles = sites_literal_text(context->plan, node, GENERATED_PROP_ID_ATOM_STYLES);
    struct json declarations, paint;
    TRY(json_parse(kinds, &declarations, error));
    TRY(json_parse(styles.some ? styles.value : TEXT("{}"), &paint, error));
    if (declarations.kind != JSON_ARRAY || paint.kind != JSON_OBJECT) {
        *error = TEXT("Expected a list of atom kinds and a map of styles");
        return false;
    }
    bool styled = false;
    bool plain = !sites_literal_text(context->plan, node, GENERATED_PROP_ID_MARKUP).some;
    EACH (kind, declarations.array) {
        if (plain && json_get(kind, TEXT("link"))) {
            *error = TEXT("Link atoms need Markdown. Use a prefix atom in a plain textarea.");
            return false;
        }
        styled |= json_get(kind, TEXT("padding")) || json_get(kind, TEXT("gap"))
                  || json_get(kind, TEXT("border")) || json_get(kind, TEXT("iconSize"));
    }
    EACH (entry, paint.object)
        styled |= entry->value.kind != JSON_ARRAY || entry->value.array.count != 0;
    if (styled) {
        *error = TEXT("Remove styles from the atom declaration. "
                      "Set color and backgroundColor on each AtomFace.");
        return false;
    }
    context->page.markdown_atoms = true;
    return true;
}

// Resolve theme tokens before giving a face to the reader. A face may refer to platform
// paint only through a literal in the plan, and has no colour profile of its own.
static struct slice wire_color(const struct plan *plan, struct slice raw) {
    struct slice text = slice_trim(raw);
    if (!text.length
        || (slice_contains(raw, TEXT("-exact-platform-color(")) && !slice_list_has(plan->strings, raw)))
        return (struct slice){};
    struct color_value_option color = color_value_parse_light_dark(text);
    if (!color.some) {
        struct style_color_option fixed = style_color_parse(text);
        if (!fixed.some)
            return (struct slice){};
        color.value = (struct color_value){COLOR_VALUE_FIXED, .fixed = fixed.value};
    }
    struct builder wire = {};
    gradient_color_text(&wire, color.value, COLOR_TEXT_WIRE);
    return built(&wire);
}

static void resolve_faces(const struct plan *plan, struct atoms *atoms) {
    if (!atoms->faces.count)
        return;
    struct theme_scope theme = theme_batch_bind(plan);
    struct declaration_scope profiles = profiled_declarations((struct slice_slice_slice_triple_list){});
    EACH (entry, atoms->faces) {
        entry->value.color = wire_color(plan, entry->value.color);
        entry->value.background_color = wire_color(plan, entry->value.background_color);
    }
    declaration_scope_drop(&profiles);
    theme_scope_drop(&theme);
}

struct slice web_markdown_ink(const struct plan *plan) {
    struct builder out = {};
    struct theme_scope theme = theme_batch_bind(plan);
    struct declaration_scope profiles = profiled_declarations((struct slice_slice_slice_triple_list){});
    EACH (token, plan->theme) {
        struct slice name = plan_str(plan, token->name);
        struct slice css = wire_color(plan, name);
        if (!css.length)
            continue;
        put_format(&out, "{}:{},", json_print(json_text(name)), json_print(json_text(css)));
    }
    declaration_scope_drop(&profiles);
    theme_scope_drop(&theme);
    return built(&out);
}

static struct u32_option markdown_parent(const struct plan *plan, const struct nodes_row *node) {
    struct u32_option parent = node->parent, arm = node->arm;
    while (!parent.some && arm.some) {
        const struct regions_row *region = plan_region(plan, plan_arm(plan, arm.value)->region);
        parent = region->parent;
        arm = region->arm;
    }
    return parent;
}

bool web_markdown_preview(const struct plan *plan, uint32_t site) {
    struct u32_option parent = markdown_parent(plan, &plan->nodes.at[site]);
    return parent.some && web_selects_source(plan, &plan->nodes.at[parent.value]);
}

bool web_markdown_aligned(const struct plan *plan, uint32_t site) {
    for (;;) {
        const struct nodes_row *node = &plan->nodes.at[site];
        EACH (binding, sites_node_bindings(plan, node))
            if (bindings_row_is_style(*binding, GENERATED_STYLE_ID_TEXT_ALIGN)
                || bindings_row_is_style(*binding, GENERATED_STYLE_ID_DIRECTION))
                return true;
        struct u32_option parent = markdown_parent(plan, node);
        if (!parent.some)
            return false;
        site = parent.value;
    }
}

static bool link_allowed(struct slice raw, struct slice href, bool *external) {
    struct url_refusal refusal;
    if (!href.length || !url_admit_url_scheme(raw, URL_SINK_HREF, (struct slice_list){}, &refusal))
        return false;
    struct slice scheme;
    if (!slice_split_once(href, TEXT(":"), &scheme, nullptr)
        || !slice_in(slice_ascii_lower(scheme), "http", "https", "mailto", "tel"))
        return true;
    struct web_url parsed;
    struct slice error;
    if (!web_url_parse(href, &parsed, &error))
        return false;
    *external = slice_in(parsed.scheme, "http", "https");
    return true;
}

static bool link_target(void *, struct slice raw, struct slice *href, bool *external, struct slice *) {
    // A Markdown document can link to other paths served by the same host.
    if (!link_allowed(raw, *href, external))
        *href = (struct slice){};
    return true;
}

// A fixed paragraph has no browser parser. Its first element carries the original
// source and the UTF-16 widths between rendered line breaks.
static void fixed_paragraph(struct builder *out, struct slice markup, struct slice source,
                            struct markdown_pieces_piece_list runs, bool structured) {
    if (!markup.length)
        return;
    struct builder map = {};
    put_byte(&map, '[');
    wire_json_string(&map, source);
    put(&map, TEXT(",["));
    bool comma = false;
    EACH (piece, runs) {
        struct slice text = piece->text;
        if (structured && piece->hang && piece->role == PIECES_ROLE_MARKER) {
            struct slice marker = text;
            while (slice_starts(marker, TEXT("▎ ")))
                marker = slice_from(marker, TEXT("▎ ").length);
            text = slice_to(text, text.length - marker.length);
        }
        if (!slice_trim_end_of(text, TEXT("\n")).length)
            continue;
        put(&map, comma ? TEXT(",[[") : TEXT("[["));
        comma = true;
        for (;;) {
            struct slice line = text;
            bool more = slice_split_once(text, TEXT("\n"), &line, &text);
            struct offsets units = offsets_new(line);
            wire_push_u32(&map, offsets_to16(&units, line.length));
            if (!more)
                break;
            put_byte(&map, ',');
        }
        if (piece->source.some)
            put_format(&map, "],{},{}]", piece->source.value.start, piece->source.value.end);
        else
            put(&map, TEXT("],null,null]"));
    }
    put(&map, TEXT("]]"));
    uint32_t at = 1;
    while (at < markup.length && is_ascii_alphanumeric(markup.at[at]))
        at++;
    put(out, slice_to(markup, at));
    web_attribute(out, TEXT("data-exact-source-ranges"), built(&map));
    // HTML parsing normalizes a literal CR, changing the source of the line.
    put(out, slice_replace(slice_from(markup, at), TEXT("\r"), TEXT("&#13;")));
}

bool web_markdown(struct web_projection *context, uint32_t site, struct slice source, struct slice kinds,
                  struct slice faces, struct slice *error) {
    bool preview = web_markdown_preview(context->plan, site);
    if (preview && kinds.length) {
        *error = TEXT("A column with `data-markdown-source` needs the source of each paragraph as written. "
                      "Remove `atoms` from the text in it.");
        return false;
    }
    if (kinds.length)
        TRY(web_atom_declarations(context, site, kinds, error));
    if (u32_set_has(context->page.live_readers, site)) {
        // Before the module loads, selection offsets refer to the literal source.
        web_escape(&context->page.markup, source);
        return true;
    }
    uint32_t start = context->page.markup.length;
    struct atoms atoms = atoms_parse(kinds, faces);
    resolve_faces(context->plan, &atoms);
    struct style_analysis analysis = style_analyze_for_pieces(source, &atoms, false);
    struct markdown_pieces_piece_list runs = pieces_flatten(source, &atoms, &analysis, preview);
    struct styled styled = style_with(source, (struct range_option){}, &atoms);
    struct reader_layout layout = {.out = &context->page.markup, .context = context, .link = link_target};
    layout.atom_press = sites_handles(context->plan, &context->plan->nodes.at[site], EVENT_KIND_ATOMPRESS);
    struct builder paragraph = {};
    if (preview)
        layout.out = &paragraph;
    TRY(web_reader_layout(&layout, runs, styled.paragraphs, web_markdown_aligned(context->plan, site),
                          error));
    if (preview)
        fixed_paragraph(&context->page.markup, built(&paragraph), source, runs, layout.structured);
    context->page.markdown_inside |= layout.markers.inside;
    context->page.markdown_outside |= layout.markers.outside;
    const struct web_scope *scope = context->scope;
    // A node with its own live binding already uses the action's DOM key.
    if (scope && scope->reader_table && scope->reader_table->capture) {
        struct builder *table = &scope->reader_table->rows;
        if (table->length)
            put_byte(table, ',');
        put_byte(table, '[');
        TRY(web_emit_value(plan_value_str(scope->row_key), table, error));
        put_format(table, ",[{{key:'m{}-0'", site);
        if (context->page.hidden || web_development(context)) {
            struct slice body = slice_from(built(&context->page.markup), start);
            put(table, TEXT(",html:"));
            TRY(web_emit_value(plan_value_str(body), table, error));
            if (context->page.hidden)
                context->page.markup.length = start;
        }
        put(table, TEXT("}]]"));
    }
    return true;
}

// Plain Markdown fragments shared by documents and conversations.
static void chat_attr(PangoAttrList *attrs, PangoAttribute *attr, guint start, guint end) {
    attr->start_index = start;
    attr->end_index = end;
    pango_attr_list_change(attrs, attr);
}

static void chat_markdown(GtkLabel *label, const char *source, PangoAttrList *attrs) {
    bool code = false;
    GString *out = g_string_new(NULL);
    char **lines = g_strsplit(source, "\n", -1);
    for (int i = 0; lines[i]; ++i) {
        const char *line = lines[i];
        if (g_str_has_prefix(line, "```")) { code = !code; continue; }
        if (out->len) g_string_append_c(out, '\n');
        guint start = out->len;
        if (code) {
            g_string_append(out, line);
            chat_attr(attrs, pango_attr_family_new("monospace"), start, out->len);
            continue;
        }
        size_t heading = strspn(line, "#");
        if (heading > 0 && heading <= 6 && line[heading] == ' ') line += heading + 1;
        else heading = 0;
        if (g_str_has_prefix(line, "- ") || g_str_has_prefix(line, "* ")) {
            g_string_append(out, "• ");
            line += 2;
        }
        while (*line) {
            const char *token = g_str_has_prefix(line, "**") ? "**" :
                                *line == '`' ? "`" : *line == '*' ? "*" : NULL;
            size_t width = token ? strlen(token) : 0;
            const char *end = token ? strstr(line + width, token) : NULL;
            if (!end || end == line + width) {
                g_string_append_c(out, *line++);
                continue;
            }
            guint at = out->len;
            line += width;
            g_string_append_len(out, line, end - line);
            PangoAttribute *font = width == 2 ? pango_attr_weight_new(PANGO_WEIGHT_BOLD) :
                                   *token == '`' ? pango_attr_family_new("monospace") :
                                                   pango_attr_style_new(PANGO_STYLE_ITALIC);
            chat_attr(attrs, font, at, out->len);
            line = end + width;
        }
        if (heading) {
            chat_attr(attrs, pango_attr_weight_new(PANGO_WEIGHT_BOLD), start, out->len);
            chat_attr(attrs, pango_attr_scale_new(heading == 1 ? 1.6 : heading == 2 ? 1.35 : 1.15),
                      start, out->len);
        }
    }
    gtk_label_set_text(label, out->str);
    gtk_label_set_selectable(label, TRUE);
    g_string_free(out, TRUE);
    g_strfreev(lines);
}

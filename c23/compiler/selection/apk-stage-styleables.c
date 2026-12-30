// android/tool/src/native_views/resources.rs
#include "apk-stage-resources.h"
#include "../base/command.h"

struct resource_file {
    struct slice path, text;
    struct xml_node_list items;
};
LIST(resource_files, struct resource_file);

struct styleable {
    uint32_t declarations;
    struct slice_set names;
};
MAP(styleable_map, struct slice, struct styleable, slice_order);

static struct slice name_of(const struct xml_node *node) {
    return xml_attribute(node, TEXT(""), TEXT("name")).value;
}

static bool styleable(const struct xml_node *node) {
    return node->kind == XML_ELEMENT && slice_is(node->name.name, "declare-styleable");
}

static bool formatted(const struct xml_node *attribute) {
    if (xml_attribute(attribute, TEXT(""), TEXT("format")).some)
        return true;
    EACH (child, attribute->children)
        if (child->kind == XML_ELEMENT)
            return true;
    return false;
}

static bool rewrite_values(const struct resource_file *file, struct styleable_map groups, struct slice *error) {
    struct builder out = {};
    uint32_t start = 0;
    EACH (node, file->items) {
        if (!styleable(node))
            continue;
        struct styleable *group = styleable_map_get(groups, name_of(node));
        if (group->declarations < 2)
            continue;
        uint32_t offset = node->source.at - file->text.at;
        put(&out, slice_range(file->text, start, offset));
        start = offset + node->source.length;
        EACH (attr, node->children) {
            if (attr->kind != XML_ELEMENT || !slice_is(attr->name.name, "attr"))
                continue;
            struct slice key = name_of(attr);
            slice_set_add(&group->names, key);
            // Leave local formats in place for aapt2 to compare across libraries.
            if (!slice_contains(key, TEXT(":")) && formatted(attr))
                put(&out, attr->source);
        }
    }
    if (!start)
        return true;
    put(&out, slice_from(file->text, start));
    struct file_error io;
    if (!file_write_text(file->path, built(&out), &io)) {
        *error = io.text;
        return false;
    }
    return true;
}

bool apk_stage_styleables(struct slice values, struct slice *error) {
    struct directory_entry_list entries;
    if (!directory_entries(values, &entries, nullptr))
        return true;
    struct slice_set paths = {};
    EACH (entry, entries)
        slice_set_add(&paths, entry->path);
    struct resource_files files = {};
    struct styleable_map groups = {};
    struct xml_options options = {.nodes_limit = UINT32_MAX};
    EACH (path, paths) {
        struct xml_node *doc;
        struct slice text, reason;
        // aapt2 reports malformed input with the resource name and position.
        if (!file_read_text(*path, &text, nullptr) || !xml_parse(text, options, &doc, &reason))
            continue;
        EACH (root, doc->children) {
            if (root->kind != XML_ELEMENT)
                continue;
            PUSH(&files, {*path, text, root->children});
            EACH (node, root->children)
                if (styleable(node))
                    styleable_map_entry(&groups, name_of(node), nullptr)->declarations++;
        }
    }
    EACH (file, files)
        TRY(rewrite_values(file, groups, error));
    struct builder xml = {};
    bool combined = false;
    put(&xml, TEXT("<resources>"));
    EACH (group, groups) {
        if (group->value.declarations < 2)
            continue;
        combined = true;
        put_format(&xml, "<declare-styleable name=\"{}\">", group->key);
        EACH (name, group->value.names)
            put_format(&xml, "<attr name=\"{}\"/>", *name);
        put(&xml, TEXT("</declare-styleable>"));
    }
    if (!combined)
        return true;
    put(&xml, TEXT("</resources>"));
    struct file_error io;
    if (!file_write_text(path_join(values, TEXT("joined_styleables.xml")), built(&xml), &io)) {
        *error = io.text;
        return false;
    }
    return true;
}

// modules/schema/src/android.rs
#include "apk-stage-manifest.h"

static void metadata(struct builder *xml, struct slice name, struct slice value) {
    put_format(xml, "<meta-data android:name=\"{}\" android:value=\"{}\"/>", name, value);
}

struct slice apk_stage_component_xml(const struct android_component *component) {
    struct builder xml = {};
    put_format(&xml, "<{} android:name=\"{}\"", component->element, component->name);
    EACH (attr, component->attributes)
        put_format(&xml, " android:{}=\"{}\"", attr->key, attr->value);
    put(&xml, TEXT(">"));
    EACH (entry, component->metadata)
        metadata(&xml, entry->key, entry->value);
    EACH (property, component->properties) {
        struct slice value = slice_replace(property->value, TEXT("&"), TEXT("&amp;"));
        value = slice_replace(value, TEXT("<"), TEXT("&lt;"));
        value = slice_replace(value, TEXT(">"), TEXT("&gt;"));
        value = slice_replace(value, TEXT("\""), TEXT("&quot;"));
        put_format(&xml, "<property android:name=\"{}\" android:value=\"{}\"/>", property->key, value);
    }
    EACH (filter, component->filters)
        put(&xml, *filter);
    put_format(&xml, "</{}>", component->element);
    return built(&xml);
}

static bool refuse(struct slice *error, struct slice reason) {
    *error = reason;
    return false;
}

static bool append_children(struct builder *components, struct slice path, struct slice xml,
                            struct slice *error) {
    uint32_t open = slice_find(xml, TEXT("<application"), 0);
    if (open == NONE)
        return refuse(error, format("{} has no <application> element", path));
    uint32_t end = slice_find(xml, TEXT(">"), open);
    if (end == NONE)
        return refuse(error, format("{}: unterminated <application> tag", path));
    if (xml.at[end - 1] == '/')
        return true;
    uint32_t close = slice_rfind(xml, TEXT("</application>"));
    if (close == NONE || close <= end)
        return refuse(error, format("{}: <application> has no closing tag", path));
    EACH (line, slice_lines(slice_range(xml, end + 1, close))) {
        if (slice_trim(*line).length) {
            put(components, *line);
            put(components, TEXT("\n"));
        }
    }
    return true;
}

bool apk_stage_assemble_manifest(struct slice base, struct bundle_contribution_list selected,
                                 struct slice *manifest, struct slice *error) {
    struct slice start = TEXT("<application");
    uint32_t open = slice_find(base, start, 0);
    if (open == NONE)
        return refuse(error, TEXT("the base manifest has no <application> element"));
    uint32_t close = slice_rfind(base, TEXT("</application>"));
    if (close == NONE || close < open + start.length)
        return refuse(error, TEXT("the base manifest's <application> element has no closing tag"));

    struct slice_set permissions = {};
    struct slice_slice_pair_set merged = {};
    struct builder features = {}, queries = {}, application = {}, components = {};
    put(&application, start);
    EACH (c, selected) {
        switch (c->kind) {
        case BUNDLE_CONTRIBUTION_ANDROID_PERMISSION: {
            struct slice name = c->android_permission.name;
            if (!slice_contains(base, format("<uses-permission android:name=\"{}\"", name)))
                slice_set_add(&permissions, name);
            break;
        }
        case BUNDLE_CONTRIBUTION_ANDROID_FEATURE:
            put_format(&features, "<uses-feature android:name=\"{}\" android:required=\"{}\"/>",
                       c->android_feature.name, c->android_feature.required);
            break;
        case BUNDLE_CONTRIBUTION_ANDROID_QUERY_ACTION:
            put_format(&queries, "<intent><action android:name=\"{}\"/></intent>",
                       c->android_query_action.name);
            break;
        case BUNDLE_CONTRIBUTION_ANDROID_QUERY_PACKAGE:
            put_format(&queries, "<package android:name=\"{}\"/>", c->android_query_package.name);
            break;
        case BUNDLE_CONTRIBUTION_ANDROID_METADATA:
            metadata(&components, c->android_metadata.name, c->android_metadata.value);
            break;
        case BUNDLE_CONTRIBUTION_ANDROID_APPLICATION:
            put_format(&application, " android:{}=\"{}\"", c->android_application.attribute,
                       c->android_application.value);
            break;
        case BUNDLE_CONTRIBUTION_ANDROID_COMPONENT: {
            const struct android_component *component = &c->android_component;
            if (slice_is(component->element, "permission")) {
                put(&features, apk_stage_component_xml(component));
                put_format(&features, "<uses-permission android:name=\"{}\"/>", component->name);
            } else {
                put(&components, apk_stage_component_xml(component));
            }
            break;
        }
        case BUNDLE_CONTRIBUTION_ANDROID_MANIFEST_FRAGMENT: {
            struct slice path = c->android_manifest_fragment.path;
            struct slice xml = c->android_manifest_fragment.xml;
            if (slice_slice_pair_set_add(&merged, (struct slice_slice_pair){path, xml}))
                TRY(append_children(&components, path, xml, error));
            break;
        }
        default:
            break;
        }
    }
    struct builder out = {};
    put(&out, slice_to(base, open));
    EACH (name, permissions)
        put_format(&out, "<uses-permission android:name=\"{}\" />\n    ", *name);
    put(&out, built(&features));
    if (built(&queries).length)
        put_format(&out, "<queries>{}</queries>", queries);
    put(&out, built(&application));
    put(&out, slice_range(base, open + start.length, close));
    put(&out, built(&components));
    put(&out, slice_from(base, close));
    *manifest = built(&out);
    return true;
}

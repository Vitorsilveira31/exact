// android/tool/src/native_views/libraries.rs and libraries/approvals.rs
#include "apk-stage-approvals.h"
#include "apk-stage-manifest.h"
#include "../base/command.h"

#define APP_XML TEXT("android/AndroidManifest.xml")
#define MODULE_XML TEXT("AndroidManifest.xml")
#define STARTUP TEXT("androidx.startup.InitializationProvider")
#define ANDROID_NS TEXT("http://schemas.android.com/apk/res/android")
#define TOOLS_NS TEXT("http://schemas.android.com/tools")
#define SPECIAL_USE TEXT("android.app.PROPERTY_SPECIAL_USE_FGS_SUBTYPE")
#define TTS_ACTION TEXT("android.intent.action.TTS_SERVICE")

struct unapproved {
    struct android_component component;
    struct slice_set sources;
};

MAP(approval_map, struct slice, struct bundle_contribution, slice_order);
MAP(shared_map, struct slice, struct android_component, slice_order);
MAP(unapproved_map, struct slice, struct unapproved, slice_order);
// A missing selector sorts before a named selector. The empty string is never a valid selector.
MAP(removal_map, struct slice_slice_pair, struct slice_u32_pair_set, slice_slice_pair_order);

struct approval_state {
    struct approval_map allowed;
    struct removal_map removals;
    struct slice_set packages, protocols;
    bool removed_startup;
    struct shared_map shared;
    struct unapproved_map unapproved;
    struct slice module;
};

static int contribution_order(const void *a, const void *b) {
    return bundle_contribution_compare(a, b);
}
SET_FUNCTIONS(bundle_contribution_list, struct bundle_contribution, contribution_order);

static bool refuse(struct slice *error, struct slice message) {
    *error = message;
    return false;
}

static bool control(struct slice value) {
    for (uint32_t i = 0; i < value.length;)
        if (is_control(next_code_point(value, &i)))
            return true;
    return false;
}

static struct slice escaped(struct slice value) {
    struct slice quoted = format("{:?}", value);
    return slice_replace(slice_range(quoted, 1, quoted.length - 1), TEXT("'"), TEXT("\\'"));
}

static struct slice expanded(struct xml_name tag) {
    return tag.space.some ? format("{{{}}}{}", tag.space.value, tag.name) : tag.name;
}

static bool tag_is(const struct xml_node *node, const char *tag) {
    return node && node->kind == XML_ELEMENT && !node->name.space.some && slice_is(node->name.name, tag);
}

static struct slice_option attr(const struct xml_node *node, const char *key) {
    return xml_attribute(node, ANDROID_NS, slice_of(key));
}

static struct slice attr_or(const struct xml_node *node, const char *key, struct slice fallback) {
    struct slice_option value = attr(node, key);
    return value.some ? value.value : fallback;
}

static const struct xml_node *first_child(const struct xml_node *node) {
    EACH (child, node->children)
        if (child->kind == XML_ELEMENT)
            return child;
    return nullptr;
}

static const struct xml_node *only_child(const struct xml_node *node) {
    const struct xml_node *only = nullptr;
    EACH (child, node->children) {
        if (child->kind != XML_ELEMENT)
            continue;
        if (only)
            return nullptr;
        only = child;
    }
    return only;
}

bool apk_stage_module_service(const struct android_component *component) {
    return slice_is(component->element, "service")
           && (slice_starts(component->name, TEXT("exact.local."))
               || slice_starts(component->name, TEXT("exact.modules.")));
}

static bool playback_permission(const struct bundle_contribution *item) {
    return item->kind == BUNDLE_CONTRIBUTION_ANDROID_PERMISSION
           && slice_in(item->android_permission.name, "android.permission.FOREGROUND_SERVICE",
                       "android.permission.FOREGROUND_SERVICE_MEDIA_PLAYBACK");
}

static bool placeholder(struct slice name) {
    return slice_in(name, "EXACT_PACKAGE", "EXACT_APP_NAME");
}

static bool identifier(struct slice name) {
    if (name.length < 2 || placeholder(name))
        return false;
    EACH (part, slice_split(name, TEXT("."))) {
        if (!part->length || !(is_ascii_letter((unsigned char)part->at[0]) || part->at[0] == '_'))
            return false;
        for (uint32_t i = 1; i < part->length; i++)
            if (!is_ascii_alphanumeric((unsigned char)part->at[i]) && part->at[i] != '_')
                return false;
    }
    return true;
}

static bool class_name(struct slice name) {
    EACH (part, slice_split(name, TEXT("$")))
        if (!identifier(*part))
            return false;
    return true;
}

static bool component_name(struct slice name) {
    return class_name(name) && slice_contains(name, TEXT("."))
           && !slice_in(name, "exact.android.ExactActivity", "exact.android.ExactDocumentActivity");
}

static bool address(struct slice value) {
    if (slice_is(value, "${applicationId}"))
        return true;
    if (placeholder(value))
        return false;
    struct slice host = value;
    slice_strip_prefix(value, TEXT("${applicationId}."), &host);
    EACH (part, slice_split(host, TEXT("."))) {
        if (!part->length)
            return false;
        for (uint32_t i = 0; i < part->length; i++) {
            unsigned char c = part->at[i];
            if (!is_ascii_alphanumeric(c) && c != '-' && c != '_')
                return false;
        }
    }
    return true;
}

static bool valid_scheme(struct slice scheme) {
    if (!scheme.length || !is_ascii_letter((unsigned char)scheme.at[0]))
        return false;
    for (uint32_t i = 1; i < scheme.length; i++) {
        unsigned char c = scheme.at[i];
        if (!is_ascii_alphanumeric(c) && c != '+' && c != '.' && c != '-')
            return false;
    }
    return true;
}

static bool literal(struct slice value) {
    struct slice start = slice_trim_start(value);
    return start.length && start.at[0] != '@' && start.at[0] != '?' && !control(value)
           && !slice_contains(value, TEXT("\\")) && !slice_contains(value, TEXT("${"))
           && !slice_contains(value, TEXT("EXACT_PACKAGE")) && !slice_contains(value, TEXT("EXACT_APP_NAME"));
}

static bool intent_filter(const struct xml_node *node, struct slice *out) {
    struct slice_option priority = attr(node, "priority");
    if (node->attributes.count != (uint32_t)priority.some)
        return false;
    struct builder xml = {};
    if (priority.some) {
        int32_t n;
        if (!slice_i32(priority.value, &n))
            return false;
        put_format(&xml, "<intent-filter android:priority=\"{}\">", n);
    } else
        put(&xml, TEXT("<intent-filter>"));
    bool action = false;
    EACH (child, node->children) {
        if (child->kind != XML_ELEMENT)
            continue;
        if (first_child(child) || child->name.space.some)
            return false;
        struct slice tag = child->name.name;
        if (slice_in(tag, "action", "category") && child->attributes.count == 1) {
            struct slice name = attr_or(child, "name", TEXT(""));
            if (!identifier(name)
                || slice_in(name, "android.intent.action.MAIN", "android.intent.category.LAUNCHER"))
                return false;
            action |= slice_is(tag, "action");
            put_format(&xml, "<{} android:name=\"{}\"/>", tag, name);
        } else if (slice_is(tag, "data") && child->attributes.count == 2) {
            struct slice scheme = attr_or(child, "scheme", TEXT(""));
            struct slice host = attr_or(child, "host", TEXT(""));
            if (!valid_scheme(scheme) || !address(host))
                return false;
            put_format(&xml, "<data android:scheme=\"{}\" android:host=\"{}\"/>", scheme, host);
        } else
            return false;
    }
    put(&xml, TEXT("</intent-filter>"));
    *out = built(&xml);
    return action;
}

static bool plain_attributes(const struct xml_node *node) {
    if (first_child(node))
        return false;
    EACH (a, node->attributes) {
        if (!a->name.space.some || !slice_equal(a->name.space.value, ANDROID_NS) || placeholder(a->value))
            return false;
        for (uint32_t i = 0; i < a->value.length; i++) {
            unsigned char c = a->value.at[i];
            if (!is_ascii_alphanumeric(c)
                && !slice_contains(TEXT("._@:/-|$"), slice_range(a->value, i, i + 1)))
                return false;
        }
    }
    return true;
}

static bool add_child(struct android_component *component, const struct xml_node *child) {
    if (tag_is(child, "intent-filter")) {
        struct slice xml;
        if (!intent_filter(child, &xml))
            return false;
        PUSH(&component->filters, xml);
        return true;
    }
    struct slice_option name = attr(child, "name"), value = attr(child, "value");
    if (!name.some || !value.some || child->attributes.count != 2 || first_child(child))
        return false;
    struct slice_slice_map *dest;
    if (tag_is(child, "meta-data")) {
        if (!plain_attributes(child))
            return false;
        EACH (part, slice_split(name.value, TEXT(":")))
            if (!class_name(*part))
                return false;
        dest = &component->metadata;
    } else if (tag_is(child, "property")) {
        struct slice *types = slice_slice_map_get(component->attributes, TEXT("foregroundServiceType"));
        if (!types || !slice_equal(name.value, SPECIAL_USE) || !literal(value.value)
            || !slice_list_has(slice_split(*types, TEXT("|")), TEXT("specialUse")))
            return false;
        dest = &component->properties;
    } else
        return false;
    bool fresh;
    *slice_slice_map_entry(dest, name.value, &fresh) = value.value;
    return fresh;
}

static struct slice refused_child(const struct xml_node *node) {
    struct android_component component = {};
    EACH (a, node->attributes)
        if (a->name.space.some && slice_equal(a->name.space.value, ANDROID_NS))
            slice_slice_map_put(&component.attributes, a->name.name, a->value);
    EACH (child, node->children) {
        if (child->kind != XML_ELEMENT || add_child(&component, child))
            continue;
        struct slice name = attr_or(child, "name", TEXT(""));
        if (slice_is(child->name.name, "property") && slice_equal(name, SPECIAL_USE))
            return format(" Its property {} needs one literal value and the service type specialUse.", name);
        struct slice label = slice_trim_end(format("{} {}", child->name.name, name));
        return format(" Its child {} is not supported.", escaped(label));
    }
    return TEXT("");
}

static bool word(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++)
        if (!is_ascii_letter((unsigned char)text.at[i]))
            return false;
    return text.length != 0;
}

static bool valid_attribute(struct slice tag, struct slice key, struct slice value) {
    bool boolean = slice_in(value, "true", "false");
    struct slice suffix;
    if (slice_is(key, "exported"))
        return boolean;
    if (slice_is(key, "enabled"))
        return boolean || (slice_strip_prefix(value, TEXT("@bool/"), &suffix) && identifier(suffix));
    if (slice_is(key, "permission"))
        return identifier(value) && slice_contains(value, TEXT("."));
    if (slice_is(key, "directBootAware"))
        return boolean && slice_in(tag, "provider", "receiver", "service");
    if (slice_is(key, "visibleToInstantApps"))
        return boolean && slice_in(tag, "activity", "provider", "service");
    if ((slice_is(tag, "service") && slice_is(key, "foregroundServiceType"))
        || (slice_is(tag, "activity") && slice_is(key, "configChanges"))) {
        EACH (part, slice_split(value, TEXT("|")))
            if (!word(*part))
                return false;
        return true;
    }
    if (slice_is(tag, "activity")) {
        if (slice_in(key, "excludeFromRecents", "stateNotNeeded"))
            return boolean;
        if (slice_is(key, "launchMode"))
            return word(value);
        if (slice_is(key, "theme"))
            return (slice_strip_prefix(value, TEXT("@style/"), &suffix)
                    || slice_strip_prefix(value, TEXT("@android:style/"), &suffix))
                   && identifier(suffix);
    }
    if (slice_is(tag, "provider")) {
        if (slice_is(key, "multiprocess"))
            return boolean;
        if (slice_is(key, "initOrder"))
            return slice_i32(value, &(int32_t){});
        if (slice_is(key, "grantUriPermissions"))
            return slice_is(value, "false");
        if (slice_is(key, "authorities"))
            return address(value);
    }
    if (slice_is(tag, "activity-alias") && slice_is(key, "targetActivity"))
        return class_name(value);
    return slice_is(tag, "service") && slice_is(key, "stopWithTask") && boolean;
}

static bool component(const struct xml_node *node, struct bundle_contribution *out) {
    struct slice name = attr_or(node, "name", TEXT("")), tag = node->name.name;
    if (!component_name(name))
        return false;
    struct android_component c = {.name = name, .element = tag};
    EACH (a, node->attributes) {
        struct slice key = a->name.name, value = a->value;
        if (!a->name.space.some)
            return false;
        if (slice_equal(a->name.space.value, TOOLS_NS)
            && ((slice_is(key, "node") && slice_is(value, "merge")) || slice_in(key, "ignore", "targetApi")))
            continue;
        if (!slice_equal(a->name.space.value, ANDROID_NS))
            return false;
        if (slice_is(key, "name") || (slice_is(key, "enabled") && slice_is(value, "true"))
            || (slice_is(key, "fitsSystemWindows") && slice_is(tag, "activity")
                && slice_in(value, "true", "false")))
            continue;
        if (!valid_attribute(tag, key, value))
            return false;
        slice_slice_map_put(&c.attributes, key, value);
    }
    const struct slice *flag = slice_slice_map_get(c.attributes, TEXT("exported"));
    if (!flag)
        return false;
    bool exported = slice_is(*flag, "true");
    bool guarded = slice_slice_map_has(c.attributes, TEXT("permission"))
                   || (slice_is(tag, "provider") && slice_is(attr_or(node, "enabled", TEXT("")), "false"));
    if (exported && !slice_is(tag, "activity") && !guarded)
        return false;
    if (slice_is(tag, "provider") && !slice_slice_map_has(c.attributes, TEXT("authorities")))
        return false;
    if (slice_is(tag, "activity-alias") && !slice_slice_map_has(c.attributes, TEXT("targetActivity")))
        return false;
    EACH (child, node->children)
        if (child->kind == XML_ELEMENT && !add_child(&c, child))
            return false;
    if (slice_is(tag, "activity") && (exported != (c.filters.count != 0) || (!exported && c.metadata.count)))
        return false;
    SORT(&c.filters, slice_order);
    *out =
        (struct bundle_contribution){.kind = BUNDLE_CONTRIBUTION_ANDROID_COMPONENT, .android_component = c};
    return true;
}

static bool own_permission(const struct xml_node *node, struct slice name, struct bundle_contribution *out) {
    struct slice suffix;
    if (!slice_strip_prefix(name, TEXT("${applicationId}."), &suffix) || !identifier(suffix)
        || first_child(node))
        return false;
    bool declaration = slice_is(node->name.name, "permission") && node->attributes.count == 2
                       && slice_is(attr_or(node, "protectionLevel", TEXT("")), "signature");
    if (!declaration && !(slice_is(node->name.name, "uses-permission") && node->attributes.count == 1))
        return false;
    struct android_component c = {.element = TEXT("permission"), .name = name};
    slice_slice_map_put(&c.attributes, TEXT("protectionLevel"), TEXT("signature"));
    *out =
        (struct bundle_contribution){.kind = BUNDLE_CONTRIBUTION_ANDROID_COMPONENT, .android_component = c};
    return true;
}

static struct bundle_contribution permission(struct slice name) {
    return (struct bundle_contribution){.kind = BUNDLE_CONTRIBUTION_ANDROID_PERMISSION,
                                        .android_permission = {name}};
}

static bool parse_element(const struct xml_node *node, struct slice parent, struct slice name,
                          struct bundle_contribution *out) {
    struct slice tag = node->name.name;
    if (slice_is(parent, "application/")
        && slice_in(tag, "activity", "provider", "activity-alias", "receiver", "service"))
        return component(node, out);
    if (!plain_attributes(node) || !attr(node, "name").some)
        return false;
    if ((!parent.length && slice_is(tag, "uses-feature"))
        || (slice_is(parent, "application/") && slice_is(tag, "uses-library"))) {
        struct slice_option required = attr(node, "required");
        if (node->attributes.count != 1u + required.some
            || (required.some && !slice_in(required.value, "true", "false")))
            return false;
        if (!parent.length) {
            out->kind = BUNDLE_CONTRIBUTION_ANDROID_FEATURE;
            out->android_feature.name = name;
            out->android_feature.required = !required.some || slice_is(required.value, "true");
        } else {
            out->kind = BUNDLE_CONTRIBUTION_ANDROID_COMPONENT;
            out->android_component = (struct android_component){.element = tag, .name = name};
            slice_slice_map_put(&out->android_component.attributes, TEXT("required"),
                                required.some ? required.value : TEXT("true"));
        }
        return true;
    }
    if (slice_is(parent, "application/") && slice_is(tag, "meta-data")) {
        struct slice_option value = attr(node, "value");
        if (!value.some || node->attributes.count != 2)
            return false;
        out->kind = BUNDLE_CONTRIBUTION_ANDROID_METADATA;
        out->android_metadata.name = name;
        out->android_metadata.value = value.value;
        return true;
    }
    if (node->attributes.count != 1)
        return false;
    if (!parent.length && slice_is(tag, "uses-permission"))
        *out = permission(name);
    else if (slice_is(parent, "queries/") && slice_is(tag, "action"))
        *out = (struct bundle_contribution){.kind = BUNDLE_CONTRIBUTION_ANDROID_QUERY_ACTION,
                                            .android_query_action = {name}};
    else if (slice_is(parent, "queries/") && slice_is(tag, "package"))
        *out = (struct bundle_contribution){.kind = BUNDLE_CONTRIBUTION_ANDROID_QUERY_PACKAGE,
                                            .android_query_package = {name}};
    else
        return false;
    return true;
}

static bool startup(const struct android_component *c) {
    return slice_equal(c->name, STARTUP) && slice_is(c->element, "provider");
}

static bool in_parts(const struct android_component *c) {
    return startup(c) || slice_is(c->element, "service");
}

static void merge_component(struct android_component *whole, const struct android_component *part) {
    EACH (a, part->attributes)
        slice_slice_map_put(&whole->attributes, a->key, a->value);
    EACH (m, part->metadata)
        slice_slice_map_put(&whole->metadata, m->key, m->value);
    EACH (p, part->properties)
        slice_slice_map_put(&whole->properties, p->key, p->value);
    EACH (filter, part->filters)
        if (!slice_list_has(whole->filters, *filter))
            PUSH(&whole->filters, *filter);
}

static bool select_item(struct apk_stage_approvals *a, struct slice key,
                        const struct bundle_contribution *item) {
    struct approval_state *state = a->state;
    const struct bundle_contribution *allowed = approval_map_get(state->allowed, key);
    if (!allowed)
        return false;
    if (item->kind == BUNDLE_CONTRIBUTION_ANDROID_COMPONENT && allowed->kind == item->kind
        && in_parts(&item->android_component)) {
        const struct android_component *part = &item->android_component;
        struct android_component expected = android_component_clone(&allowed->android_component);
        RETAIN(m, &expected.metadata, slice_slice_map_has(part->metadata, m->key));
        if (slice_is(part->element, "service")) {
            RETAIN(p, &expected.properties, slice_slice_map_has(part->properties, p->key));
            RETAIN(b, &expected.attributes, slice_slice_map_has(part->attributes, b->key));
            RETAIN(f, &expected.filters, slice_list_has(part->filters, *f));
        }
        if (!android_component_equal(&expected, part))
            return false;
        bool fresh;
        struct android_component *whole = shared_map_entry(&state->shared, key, &fresh);
        if (fresh)
            *whole = *part;
        else
            merge_component(whole, part);
    } else if (bundle_contribution_equal(item, allowed))
        bundle_contribution_list_add(&a->selected, *item);
    else
        return false;
    return true;
}

static bool check_routes(const struct approval_state *state, const struct xml_node *node, struct slice name,
                         struct slice *error) {
    EACH (filter, node->children) {
        if (!tag_is(filter, "intent-filter"))
            continue;
        bool view = false;
        EACH (child, filter->children)
            if (tag_is(child, "action")
                && slice_is(attr_or(child, "name", TEXT("")), "android.intent.action.VIEW"))
                view = true;
        if (!view)
            continue;
        EACH (child, filter->children) {
            struct slice_option scheme = attr(child, "scheme");
            if (scheme.some && slice_set_has(state->protocols, slice_ascii_lower(scheme.value)))
                return refuse(error, format("{} and app.json protocol_handlers both handle {}. Choose a "
                                            "distinct app scheme or remove the library activity.",
                                            name, scheme.value));
        }
    }
    return true;
}

static bool removable(struct slice parent, struct slice tag) {
    if (!parent.length)
        return slice_in(tag, "uses-permission", "uses-feature");
    if (slice_is(parent, "application/"))
        return slice_in(tag, "activity", "meta-data", "provider", "receiver", "activity-alias", "service",
                        "uses-library");
    return slice_is(parent, "queries/") && slice_in(tag, "action", "package");
}

static bool unsupported(const struct xml_node *node, struct slice key, struct slice parent, bool archive,
                        struct slice *error) {
    struct slice remedy =
        archive && removable(parent, node->name.name)
            ? TEXT("Drop it with tools:node=\"remove\" in the app's android/AndroidManifest.xml")
            : TEXT("Remove this element");
    struct slice reason = {};
    if (!slice_is(node->name.name, "activity") && slice_is(attr_or(node, "exported", TEXT("")), "true")
        && !attr(node, "permission").some)
        reason = TEXT(" It is exported without a permission.");
    else if (slice_is(parent, "application/"))
        reason = refused_child(node);
    return refuse(
        error,
        format(
            "unsupported Android contribution {}.{} {} or use a library without it (LLP 1172.008.003 D2–D3).",
            key, reason, remedy));
}

static void reject_component(struct approval_state *state, struct slice key, struct slice source,
                             const struct android_component *c) {
    bool fresh;
    struct unapproved *u = unapproved_map_entry(&state->unapproved, key, &fresh);
    if (fresh) {
        const struct bundle_contribution *allowed = approval_map_get(state->allowed, key);
        bool approved_part = allowed && allowed->kind == BUNDLE_CONTRIBUTION_ANDROID_COMPONENT && in_parts(c);
        u->component = android_component_clone(approved_part ? &allowed->android_component : c);
    }
    merge_component(&u->component, c);
    slice_set_add(&u->sources, escaped(source));
}

struct manifest_input {
    struct apk_stage_approvals *a;
    struct slice source, package, text;
    struct slice_option archive;
    struct slice_slice_pair_set *requests;
    struct slice_list *refusals;
};

static bool element(const struct manifest_input *input, struct slice source, struct slice parent,
                    const struct xml_node *node, struct slice *error) {
    struct apk_stage_approvals *a = input->a;
    struct approval_state *state = a->state;
    bool app = slice_equal(source, APP_XML);
    struct slice package = input->package;
    if (input->archive.some && package.length)
        slice_set_add(&state->packages, package);
    if (slice_is(parent, "queries/") && !tag_is(node, "package")) {
        if (!tag_is(node, "intent"))
            return refuse(error, TEXT("Use an intent with one action or a package in queries."));
        if (!first_child(node))
            return refuse(error, TEXT("Expected a query action."));
        if (node->attributes.count || !tag_is(only_child(node), "action"))
            return refuse(error, TEXT("Use one literal action per library query intent."));
        node = only_child(node);
    }
    struct slice tag = node->name.name, name = attr_or(node, "name", TEXT(""));
    struct bundle_contribution item = {};
    bool own = !parent.length && own_permission(node, name, &item);
    struct slice key = own ? format("permission {}", name)
                           : slice_trim_end(format("{}{} {}", parent, expanded(node->name), name));
    bool named = slice_is(parent, "application/") ? class_name(name) : own || identifier(name);
    if (node->name.space.some || !named)
        return unsupported(node, key, parent, input->archive.some, error);
    struct slice_option instruction = xml_attribute(node, TOOLS_NS, TEXT("node"));
    if (app && instruction.some && slice_is(instruction.value, "remove")) {
        struct slice_option selector = xml_attribute(node, TOOLS_NS, TEXT("selector"));
        if (first_child(node) || node->attributes.count != 2u + selector.some
            || (selector.some && !selector.value.length) || !removable(parent, tag))
            return unsupported(node, key, parent, input->archive.some, error);
        struct slice_slice_pair removal = {key, selector.some ? selector.value : TEXT("")};
        if (removal_map_has(state->removals, removal))
            return refuse(error, format("Duplicate removal for {}. Keep one marker.", key));
        removal_map_put(&state->removals, removal, (struct slice_u32_pair_set){});
        return true;
    }
    if (app && own && slice_is(tag, "uses-permission"))
        return true;
    bool parsed = own || parse_element(node, parent, name, &item);
    if (app) {
        if (!parsed)
            return unsupported(node, key, parent, input->archive.some, error);
        if (item.kind == BUNDLE_CONTRIBUTION_ANDROID_PERMISSION)
            slice_slice_pair_set_add(input->requests, (struct slice_slice_pair){name, source});
        bool fresh;
        *approval_map_entry(&state->allowed, key, &fresh) = item;
        if (!fresh)
            return refuse(error, format("Duplicate approval for {}. Keep one declaration.", key));
        return true;
    }
    if (input->archive.some) {
        bool remove = false;
        EACH (marker, state->removals) {
            struct slice selector = marker->key.second;
            if (!slice_equal(marker->key.first, key) || (selector.length && !slice_equal(selector, package)))
                continue;
            bool optional =
                parsed && item.kind == BUNDLE_CONTRIBUTION_ANDROID_FEATURE && !item.android_feature.required;
            if (remove || (slice_is(tag, "uses-feature") && !optional))
                return refuse(
                    error,
                    format("Cannot remove {}. Keep required features and use at most one matching marker.",
                           key));
            uint32_t offset = (uint32_t)(node->source.at - input->text.at);
            slice_u32_pair_set_add(&marker->value, (struct slice_u32_pair){input->archive.value, offset});
            state->removed_startup |= slice_equal(name, STARTUP) && slice_is(package, "androidx.startup")
                                      && slice_is(tag, "provider");
            remove = true;
        }
        if (remove)
            return true;
    }
    if (!parsed)
        return unsupported(node, key, parent, input->archive.some, error);
    if (item.kind == BUNDLE_CONTRIBUTION_ANDROID_COMPONENT) {
        if (startup(&item.android_component)) {
            EACH (entry, item.android_component.metadata)
                if (slice_starts(entry->value, TEXT("@")))
                    return refuse(error, format("{} metadata {} uses {}. In the library and its approval, "
                                                "write the literal value.",
                                                STARTUP, entry->key, entry->value));
        }
        if (slice_in(tag, "activity", "activity-alias"))
            TRY(check_routes(state, node, name, error));
    }
    if (item.kind == BUNDLE_CONTRIBUTION_ANDROID_PERMISSION)
        slice_slice_pair_set_add(input->requests, (struct slice_slice_pair){name, source});
    else if (!select_item(a, key, &item)) {
        if (item.kind != BUNDLE_CONTRIBUTION_ANDROID_COMPONENT)
            return refuse(error, format("Approve {} with matching attributes in the app's {}. Use a library "
                                        "without it if it is unwanted.",
                                        key, APP_XML));
        reject_component(state, key, source, &item.android_component);
    }
    return true;
}

static void report(const struct manifest_input *input, struct slice message) {
    struct slice line = format("{}: {}", input->source, message);
    PUSH(input->refusals, control(line) ? format("{:?}", line) : line);
}

static bool tts_query(const struct xml_node *node) {
    const struct xml_node *action = only_child(node);
    return tag_is(node, "intent") && !node->attributes.count && tag_is(action, "action")
           && !first_child(action) && action->attributes.count == 1
           && slice_equal(attr_or(action, "name", TEXT("")), TTS_ACTION);
}

static void check_element(const struct manifest_input *input, struct slice parent,
                          const struct xml_node *node) {
    struct slice source = input->source;
    if (slice_equal(source, MODULE_XML) && !tag_is(node, "uses-permission")) {
        if (slice_is(parent, "queries/") && tts_query(node)) {
            struct bundle_contribution item = {.kind = BUNDLE_CONTRIBUTION_ANDROID_QUERY_ACTION,
                                               .android_query_action = {TTS_ACTION}};
            bundle_contribution_list_add(&input->a->selected, item);
            return;
        }
        struct slice name = attr_or(node, "name", TEXT(""));
        if (!slice_is(parent, "application/") || !tag_is(node, "service")) {
            report(input, format("unsupported Android contribution {}{} {}. Remove this element from the "
                                 "module manifest (LLP 1172.008.003 D2–D3).",
                                 parent, expanded(node->name), name));
            return;
        }
        struct slice module = input->a->state->module;
        source = format("modules/{}/android/{}", module, source);
        struct slice package = format("exact.local.{}", slice_replace(module, TEXT("-"), TEXT("_")));
        if (!slice_starts(name, format("{}.", package))) {
            report(
                input,
                format(
                    "Declare the service {} in the module's package, as {}.<Class> (LLP 1172.008.003 D2–D3).",
                    name, package));
            return;
        }
    }
    struct slice issue;
    if (!element(input, source, parent, node, &issue))
        report(input, issue);
}

static void check_sdk(const struct manifest_input *input, const struct xml_node *node, uint32_t api) {
    bool library = slice_ends(input->source, TEXT("!/AndroidManifest.xml"));
    struct slice_option min = attr(node, "minSdkVersion");
    bool target = library && attr(node, "targetSdkVersion").some;
    bool lifted = library && xml_attribute(node, TOOLS_NS, TEXT("overrideLibrary")).some;
    if (first_child(node) || node->attributes.count != (uint32_t)min.some + target + lifted)
        report(input, library ? TEXT("unsupported uses-sdk declaration. Keep only android:minSdkVersion, "
                                     "android:targetSdkVersion and tools:overrideLibrary.")
                              : TEXT("unsupported uses-sdk declaration. Keep only android:minSdkVersion."));
    struct slice raw = min.some ? min.value : TEXT("1");
    struct slice value = slice_trim(raw), digits = slice_trim_start_of(value, TEXT("+-"));
    int64_t number;
    if (slice_starts(digits, TEXT("_")) || slice_ends(digits, TEXT("_")) || slice_contains(digits, TEXT("__"))
        || !slice_i64(slice_replace(value, TEXT("_"), TEXT("")), &number))
        report(input, format("invalid minSdkVersion {}. Use a literal API level.", raw));
    else if (number > api)
        report(input, format("requires API {} but the app selects API {}. Choose a compatible library or "
                             "raise host.android.minSdkVersion if supported.",
                             number, api));
}

static void container(const struct manifest_input *input, const struct xml_node *node) {
    bool application = tag_is(node, "application");
    struct slice parent = application ? TEXT("application/") : TEXT("queries/");
    EACH (attribute, node->attributes) {
        struct slice name = attribute->name.name, value = attribute->value;
        bool known = attribute->name.space.some && slice_equal(attribute->name.space.value, ANDROID_NS)
                     && ((slice_is(name, "supportsRtl") && slice_is(value, "true"))
                         || (slice_is(name, "appComponentFactory") && component_name(value)));
        if (!application || slice_equal(input->source, MODULE_XML) || !known) {
            report(input, format("unsupported Android contribution {}{}. Remove this container attribute.",
                                 parent, name));
            continue;
        }
        struct slice key = format("application/{}", name);
        struct bundle_contribution item = {.kind = BUNDLE_CONTRIBUTION_ANDROID_APPLICATION,
                                           .android_application = {name, value}};
        if (slice_equal(input->source, APP_XML))
            approval_map_put(&input->a->state->allowed, key, item);
        else if (!select_item(input->a, key, &item))
            report(input, format("Approve {} with android:{}=\"{}\" in {}.", key, name, value, APP_XML));
    }
    if (!application && !first_child(node))
        report(input, TEXT("Remove the empty queries element."));
    EACH (child, node->children)
        if (child->kind == XML_ELEMENT)
            check_element(input, parent, child);
}

static bool manifest_text(struct slice bytes, struct slice *text) {
    const uint8_t *data = (const uint8_t *)bytes.at;
    bool little =
        bytes.length >= 2 && ((data[0] == 0xff && data[1] == 0xfe) || (data[0] == '<' && data[1] == 0));
    bool big =
        bytes.length >= 2 && ((data[0] == 0xfe && data[1] == 0xff) || (data[0] == 0 && data[1] == '<'));
    if (!little && !big) {
        *text = bytes;
        return text_is_utf8(bytes);
    }
    if (bytes.length % 2)
        return false;
    struct builder out = {};
    uint32_t high = 0;
    for (uint32_t i = 0; i < bytes.length; i += 2) {
        uint32_t value = data[i + big] | ((uint32_t)data[i + little] << 8);
        if (high) {
            if (value < 0xdc00 || value > 0xdfff)
                return false;
            value = 0x10000 + ((high - 0xd800) << 10) + (value - 0xdc00);
            high = 0;
        } else if (value >= 0xd800 && value <= 0xdbff) {
            high = value;
            continue;
        } else if (value >= 0xdc00 && value <= 0xdfff)
            return false;
        put_code_point(&out, value);
    }
    *text = built(&out);
    return !high;
}

static void manifest(struct manifest_input input, struct slice bytes, uint32_t api) {
    if (!manifest_text(bytes, &input.text)) {
        report(&input, TEXT("Invalid text encoding. Supply a valid Android manifest."));
        return;
    }
    struct xml_options options = {.allow_dtd = true, .nodes_limit = UINT32_MAX};
    struct xml_node *doc;
    struct slice error;
    if (!xml_parse(input.text, options, &doc, &error)) {
        report(&input, format("{}. Supply a valid Android manifest.", error));
        return;
    }
    const struct xml_node *root = first_child(doc);
    if (!tag_is(root, "manifest")) {
        report(&input, TEXT("expected a manifest root element. Supply a valid Android manifest."));
        return;
    }
    EACH (a, root->attributes) {
        if (!a->name.space.some && slice_is(a->name.name, "package")) {
            input.package = a->value;
            continue;
        }
        if (a->name.space.some && slice_equal(a->name.space.value, ANDROID_NS)
            && slice_in(a->name.name, "versionCode", "versionName"))
            continue;
        report(&input,
               format("unsupported Android manifest attribute {}. Remove the attribute.", expanded(a->name)));
    }
    EACH (node, root->children) {
        if (node->kind != XML_ELEMENT)
            continue;
        if (tag_is(node, "uses-sdk") && !slice_equal(input.source, APP_XML))
            check_sdk(&input, node, api);
        else if (tag_is(node, "application") || tag_is(node, "queries"))
            container(&input, node);
        else
            check_element(&input, TEXT(""), node);
    }
}

static bool parse_manifests(struct apk_stage_approvals *a, struct slice id, struct json manifests,
                            uint32_t min_sdk, struct slice_slice_pair_set *requests,
                            struct slice_list *refusals, struct slice *error) {
    if (!a->state)
        a->state = NEW(struct approval_state);
    a->state->module = id;
    while (slice_starts(a->state->module, TEXT("local/")))
        a->state->module = slice_from(a->state->module, 6);
    struct slice invalid =
        TEXT("Expected Android manifests with a source, file bytes and an optional archive digest.");
    if (manifests.kind != JSON_ARRAY)
        return refuse(error, invalid);
    EACH (row, manifests.array) {
        if (row->kind != JSON_ARRAY || row->array.count != 3)
            return refuse(error, invalid);
        const struct json *fields = row->array.at;
        if (fields[0].kind != JSON_STRING || fields[1].kind != JSON_ARRAY
            || (fields[2].kind != JSON_STRING && fields[2].kind != JSON_NULL))
            return refuse(error, invalid);
        struct slice_list issues = {};
        struct manifest_input input = {
            .a = a, .source = fields[0].string, .requests = requests, .refusals = &issues};
        if (fields[2].kind == JSON_STRING)
            input.archive = (struct slice_option){true, fields[2].string};
        struct json_list data = fields[1].array;
        char *bytes = allocate(data.count);
        for (uint32_t i = 0; i < data.count; i++) {
            uint64_t byte;
            if (!json_is_u64(&data.at[i], &byte) || byte > 255)
                return refuse(error, invalid);
            bytes[i] = (char)byte;
        }
        manifest(input, (struct slice){bytes, data.count}, min_sdk);
        EACH (issue, issues)
            PUSH(refusals, format("{} -> {}", id, *issue));
    }
    return true;
}

static bool approved_permissions(struct slice app, struct slice owner, struct slice_slice_pair_set requests,
                                 struct slice_list *out, struct slice *error) {
    *out = (struct slice_list){};
    if (!requests.count)
        return true;
    struct slice path;
    TRY(local_child(app, TEXT("app.json"), &path, error));
    struct u8_list bytes;
    struct file_error io;
    if (!file_read(path, &bytes, &io))
        return refuse(error, io.text);
    struct json config;
    struct slice reason;
    if (!json_parse(text_of_bytes(bytes), &config, &reason))
        return refuse(error, format("app.json: {}", reason));
    struct json android = json_member(&config, TEXT("android"));
    struct json permissions = json_member(&android, TEXT("permissions"));
    struct slice_set allowed = {};
    if (permissions.kind == JSON_ARRAY) {
        EACH (item, permissions.array)
            if (item->kind == JSON_STRING)
                slice_set_add(&allowed, item->string);
    }
    struct slice_list missing = {};
    EACH (request, requests) {
        struct slice name = request->first;
        if (!name.length || !slice_set_has(allowed, name))
            PUSH(&missing, format("{} -> {}: missing approval for {}. Approve it in app.json "
                                  "android.permissions or use a library without it.",
                                  owner, request->second, name));
        if (!out->count || !slice_equal(name, out->at[out->count - 1]))
            PUSH(out, name);
    }
    if (missing.count)
        return refuse(error, slice_join(missing, TEXT("\n")));
    return true;
}

bool apk_stage_approvals_init(struct apk_stage_approvals *a, struct slice app, struct slice_slice_map routes,
                              struct slice_list *refusals, struct slice *error) {
    *a = (struct apk_stage_approvals){.state = NEW(struct approval_state)};
    struct file_information info;
    struct file_error io;
    if (!file_status(path_join(app, APP_XML), &info, &io))
        return io.kind == FILE_NOT_FOUND || refuse(error, io.text);
    struct slice directory, path;
    TRY(local_child(app, TEXT("android"), &directory, error));
    TRY(local_child(directory, MODULE_XML, &path, error));
    struct u8_list bytes;
    if (!file_read(path, &bytes, &io))
        return refuse(error, io.text);
    EACH (route, routes)
        slice_set_add(&a->state->protocols, route->key);
    struct slice_slice_pair_set requests = {};
    manifest((struct manifest_input){.a = a, .source = APP_XML, .requests = &requests, .refusals = refusals},
             text_of_bytes(bytes), 0);
    struct slice_list names;
    struct slice reason;
    if (approved_permissions(app, TEXT("app"), requests, &names, &reason)) {
        EACH (name, names)
            bundle_contribution_list_add(&a->selected, permission(*name));
    } else
        PUSH(refusals, reason);
    return true;
}

bool apk_stage_approvals_inspect(struct apk_stage_approvals *a, struct slice app,
                                 struct module_schema *schema, struct json manifests, uint32_t min_sdk,
                                 struct slice_list *approved, struct slice_list *refusals,
                                 struct slice *error) {
    struct slice_slice_pair_set requests = {};
    TRY(parse_manifests(a, schema->package_id, manifests, min_sdk, &requests, refusals, error));
    TRY(approved_permissions(app, schema->package_id, requests, approved, error));
    if (!schema->slices.count)
        return refuse(error, TEXT("missing app capability slice"));
    struct bundle_contribution_list *items = &schema->slices.at[0].contributions;
    EACH (name, *approved) {
        struct bundle_contribution item = permission(*name);
        bool found = false;
        EACH (current, *items)
            if (bundle_contribution_equal(&item, current)) {
                found = true;
                break;
            }
        if (!found)
            PUSH(items, item);
    }
    return true;
}

// An explicit decision from the app takes precedence over a standard package's approval.
static struct slice_list adopt(struct approval_state *state, const struct approval_state *package) {
    struct slice_set dropped = {};
    EACH (marker, state->removals)
        slice_set_add(&dropped, marker->key.first);
    EACH (marker, package->removals)
        if (!approval_map_has(state->allowed, marker->key.first)
            && !slice_set_has(dropped, marker->key.first))
            removal_map_put(&state->removals, marker->key, marker->value);
    struct slice_list keys = {};
    EACH (entry, package->allowed) {
        if (slice_set_has(dropped, entry->key))
            continue;
        const struct bundle_contribution *app = approval_map_get(state->allowed, entry->key);
        struct bundle_contribution item = entry->value;
        if (app) {
            if (item.kind == BUNDLE_CONTRIBUTION_ANDROID_COMPONENT && app->kind == item.kind
                && in_parts(&app->android_component))
                merge_component(&item.android_component, &app->android_component);
            else
                item = *app;
        }
        approval_map_put(&state->allowed, entry->key, item);
        PUSH(&keys, entry->key);
    }
    return keys;
}

bool apk_stage_approvals_package(struct apk_stage_approvals *a, struct slice id, struct slice reviewed,
                                 struct json manifests, uint32_t min_sdk, struct slice_list *refusals,
                                 struct slice *error) {
    if (!a->state)
        a->state = NEW(struct approval_state);
    struct apk_stage_approvals package = {.state = NEW(struct approval_state)};
    struct slice_slice_pair_set allowed = {}, requests = {};
    manifest(
        (struct manifest_input){.a = &package, .source = APP_XML, .requests = &allowed, .refusals = refusals},
        reviewed, 0);
    struct slice_list keys = adopt(a->state, package.state);
    TRY(parse_manifests(a, id, manifests, min_sdk, &requests, refusals, error));
    EACH (request, requests) {
        bool found = false;
        EACH (known, allowed)
            if (slice_equal(known->first, request->first)) {
                found = true;
                break;
            }
        if (!found)
            PUSH(refusals, format("{} -> {}: {} is not in the package's reviewed manifest.", id,
                                  request->second, request->first));
    }
    EACH (key, keys)
        if (!shared_map_has(a->state->shared, *key))
            bundle_contribution_list_add(&a->selected, *approval_map_get(a->state->allowed, *key));
    return true;
}

static bool has_components(const struct apk_stage_approvals *a) {
    if (a->state->shared.count)
        return true;
    EACH (item, a->selected) {
        if (item->kind == BUNDLE_CONTRIBUTION_ANDROID_COMPONENT) {
            const struct android_component *c = &item->android_component;
            if (slice_is(c->element, "activity")) {
                if (slice_is(*slice_slice_map_get(c->attributes, TEXT("exported")), "true"))
                    return true;
            } else if (!slice_is(c->element, "uses-library")
                       || !slice_is(c->name, "androidx.window.extensions"))
                return true;
        } else if (item->kind == BUNDLE_CONTRIBUTION_ANDROID_APPLICATION || playback_permission(item))
            return true;
    }
    return false;
}

static struct slice join_set(struct slice_set set) {
    return slice_join((struct slice_list){set.at, set.count, set.room}, TEXT(", "));
}

void apk_stage_approvals_check(struct apk_stage_approvals *a, struct slice package,
                               struct slice_list *refusals) {
    if (!a->state)
        a->state = NEW(struct approval_state);
    struct approval_state *state = a->state;
    EACH (entry, state->shared) {
        struct bundle_contribution item = {.kind = BUNDLE_CONTRIBUTION_ANDROID_COMPONENT,
                                           .android_component = entry->value};
        bundle_contribution_list_add(&a->selected, item);
    }
    state->shared = (struct shared_map){};
    EACH (entry, state->unapproved) {
        struct slice xml =
            slice_replace(apk_stage_component_xml(&entry->value.component), TEXT("><"), TEXT(">\n<"));
        PUSH(refusals, format("Approve {} from {} with this element in {}, or do without it:\n{}", entry->key,
                              join_set(entry->value.sources), APP_XML, xml));
    }
    state->unapproved = (struct unapproved_map){};
    struct slice_set authorities = {}, activities = {};
    struct slice_slice_pair_list aliases = {};
    EACH (item, a->selected) {
        if (item->kind != BUNDLE_CONTRIBUTION_ANDROID_COMPONENT)
            continue;
        const struct android_component *c = &item->android_component;
        if (slice_is(c->element, "activity"))
            slice_set_add(&activities, c->name);
        else if (slice_is(c->element, "activity-alias"))
            PUSH(&aliases, (struct slice_slice_pair){
                               c->name, *slice_slice_map_get(c->attributes, TEXT("targetActivity"))});
        else if (slice_is(c->element, "provider")) {
            struct slice authority = slice_replace(*slice_slice_map_get(c->attributes, TEXT("authorities")),
                                                   TEXT("${applicationId}"), package);
            if (!slice_set_add(&authorities, authority))
                PUSH(refusals,
                     format("Duplicate provider authority {}. Use distinct authorities.", authority));
            if (startup(c) && state->removed_startup)
                PUSH(
                    refusals,
                    format(
                        "Keep {} from androidx.startup or remove every library declaration of this provider.",
                        STARTUP));
        }
    }
    EACH (alias, aliases)
        if (slice_set_has(activities, alias->first)
            || (!a->pending_sdk && !slice_set_has(activities, alias->second)))
            PUSH(refusals, format("Give activity-alias {} a distinct name and select its target activity {}.",
                                  alias->first, alias->second));
    EACH (entry, state->removals) {
        uint32_t count = entry->value.count;
        if (count == 1 || (!count && a->pending_sdk))
            continue;
        struct slice from = entry->key.second.length ? format(" from {}", entry->key.second) : TEXT("");
        PUSH(refusals, format("{}: removal of {}{} matched {} declarations. Use tools:selector to name one "
                              "declaring package or delete the marker. Selected packages [{}].",
                              APP_XML, entry->key.first, from, count, join_set(state->packages)));
    }
}

static bool build_package(struct slice_option *out, struct slice *error) {
    struct slice_option raw = environment(TEXT("EXACT_ANDROID_PACKAGE"));
    if (!raw.some || !text_is_utf8(raw.value))
        return refuse(error, TEXT("missing Android package"));
    struct slice folded = slice_replace(slice_trim(raw.value), TEXT("-"), TEXT("_"));
    bool valid = slice_contains(folded, TEXT("."));
    for (uint32_t i = 0; i < folded.length && valid; i++) {
        unsigned char c = folded.at[i];
        valid = is_ascii_alphanumeric(c) || c == '.' || c == '_';
    }
    if (!valid)
        return refuse(error, format("invalid Android package identifier {:?}", raw.value));
    *out = (struct slice_option){true, folded};
    return true;
}

bool apk_stage_approvals_publish(struct apk_stage_approvals *a, struct slice_set permissions, bool playback,
                                 struct slice_option *package, struct slice_list *refusals,
                                 struct slice *error) {
    if (!a->state)
        a->state = NEW(struct approval_state);
    EACH (name, permissions)
        bundle_contribution_list_add(&a->selected, permission(*name));
    if (playback)
        RETAIN(item, &a->selected, !playback_permission(item));
    *package = (struct slice_option){};
    bool resolved = !has_components(a) || build_package(package, error);
    apk_stage_approvals_check(a, package->some ? package->value : TEXT("${applicationId}"), refusals);
    return resolved || refusals->count;
}

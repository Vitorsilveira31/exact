// Android activity, URL grants and protocol handlers for the hybrid host.
#include "apk-stage-activity.h"
#include "apk-stage.h"
#include "apk-modules.h"
#include "../base/file.h"

static const char account_source[] = {
#embed "../../../android/tool/src/native_views/Account.kt"
};

bool apk_stage_literal(struct slice value, struct slice *out, struct slice *error) {
    if (!valid_utf8(value.at, value.length)) {
        *error = TEXT("invalid UTF-8 in Kotlin string literal");
        return false;
    }
    *out = slice_replace(json_print(json_text(value)), TEXT("$"), TEXT("\\$"));
    return true;
}

static bool put_literal(struct builder *out, struct slice value, struct slice *error) {
    struct slice quoted;
    TRY(apk_stage_literal(value, &quoted, error));
    put(out, quoted);
    return true;
}

static bool account_config(struct slice app, struct builder *out, struct slice *error) {
    struct manifest manifest;
    TRY(manifest_read(app, &manifest, error));
    struct json config = json_member(&manifest.json, TEXT("auth"));
    struct json kind = json_member(&config, TEXT("kind"));
    if (kind.kind == JSON_STRING && slice_is(kind.string, "password")) {
        *error = TEXT("app.json auth.kind `password` is not yet supported on `android`. It signs in on Linux. "
                      "Here, sign in through the browser with `oauth2-pkce` where the target supports it");
        return false;
    }
    struct auth_manifest_option provider = {};
    TRY(manifest_auth(&manifest, &provider, error));
    if (!provider.some) {
        *error = TEXT("Android sign-in requires auth in app.json");
        return false;
    }
    const struct auth_manifest *auth = &provider.value;
    if (!auth->user_info_endpoint.some) {
        *error = TEXT("Android sign-in requires auth.userInfoEndpoint");
        return false;
    }
    if (!slice_starts(auth->issuer, TEXT("https://")) || !slice_starts(auth->authorization_endpoint, TEXT("https://"))
        || !slice_starts(auth->token_endpoint, TEXT("https://"))
        || !slice_starts(auth->user_info_endpoint.value, TEXT("https://"))
        || slice_contains(auth->callback, TEXT("?"))) {
        *error = TEXT("Android sign-in needs HTTPS endpoints and a private scheme callback without a query");
        return false;
    }
    struct slice values[] = {
        auth->issuer, auth->authorization_endpoint, auth->token_endpoint, auth->user_info_endpoint.value,
        auth->client_id, auth->callback, slice_join(auth->scopes, TEXT(" ")),
    };
    for (size_t i = 0; i < sizeof values / sizeof *values; i++) {
        if (i)
            put(out, TEXT(", "));
        TRY(put_literal(out, values[i], error));
    }
    return true;
}

bool apk_stage_account(struct apk_stage_context *s, struct slice *error) {
    struct builder config = {};
    TRY(account_config(s->app, &config, error));
    TRY(apk_stage_write(s->dir, TEXT("Account.kt"), (struct slice){account_source, sizeof account_source}, error));
    put(&s->presentations, TEXT("        \"exact/account/exactSignIn\" -> emptySet<String>()\n"));
    put(&s->calls, TEXT("        \"exact/account\" -> account.reply(context, operation)\n"));
    put_format(&s->account, "    private val account = Account({}) {{ name, result ->\n", config);
    put(&s->account, TEXT("        val out = Answer()\n        when (name) {\n"));
    // Each source reads its own result fields in the plan's record order.
    const struct plan *plan = s->plan;
    EACH (source, plan->sources) {
        struct slice name = plan_str(plan, source->name);
        if (!sources_is_account_source(name))
            continue;
        bool account = slice_is(name, "exactAccount");
        const struct types_row *type = plan_type(plan, source->ty);
        put_format(&s->account, "            \"{}\" -> out.record({}) {{\n", name, type->fields.len);
        for (uint32_t i = 0; i < type->fields.len; i++) {
            struct slice key = plan_str(plan, plan_field(plan, type->fields.start + i)->name);
            const char *method;
            if (account ? slice_in(key, "state", "subject", "error") : slice_in(key, "code", "message"))
                method = "text";
            else if (!account && slice_in(key, "ok", "retryable"))
                method = "boolean";
            else {
                *error = format("unsupported Android {} field {}", name, key);
                return false;
            }
            put_format(&s->account, "                out.{}(result.{})\n", method, key);
        }
        put(&s->account, TEXT("            }\n"));
    }
    put(&s->account, TEXT("            else -> error(\"Unknown account operation\")\n"
                          "        }\n        out.finish()\n    }\n"));
    return true;
}

static bool opens(void *context, struct slice name, uint64_t argc) {
    return argc == *(const uint64_t *)context && slice_is(name, "openURL");
}

static bool prepare_open_url(struct apk_stage_context *s, struct slice *error) {
    if (queries_any_command(s->plan, opens, &(uint64_t){2})) {
        *error = TEXT("command.openURL.reply: Android cannot report whether openURL(url, id) opened. Call openURL(url).");
        return false;
    }
    s->opens_urls = queries_any_command(s->plan, opens, &(uint64_t){1});
    s->has_open_url = s->opens_urls || select_share(s->plan);
    if (!s->has_open_url)
        return true;
    struct json worlds = json_member(&s->config, TEXT("worlds"));
    bool standalone = !(worlds.kind == JSON_OBJECT && worlds.object.count);
    EACH (node, s->plan->nodes)
        if (node->node_type == GENERATED_NODE_TYPE_CANVAS)
            standalone = false;
    if (!standalone) {
        *error = format("command.{}: openURL and share require the standalone Android hybrid host.",
                        s->opens_urls ? "openURL" : "share");
        return false;
    }
    struct json config = json_member(&s->config, TEXT("open_url"));
    const struct json *schemes = json_get(&config, TEXT("schemes"));
    if (!s->opens_urls || !schemes)
        return true;
    if (schemes->kind == JSON_ARRAY) {
        EACH (scheme, schemes->array) {
            if (scheme->kind != JSON_STRING || !apk_valid_scheme(scheme->string))
                goto invalid;
            slice_set_add(&s->open_url, slice_ascii_lower(scheme->string));
        }
        return true;
    }
invalid:
    *error = TEXT("command.openURL: Declare open_url.schemes as an array of URL schemes in app.json.");
    return false;
}

bool apk_orientation(const struct json *config, struct slice_option *name, uint32_t *value, struct slice *error) {
    static const struct {
        const char *word, *name;
        uint32_t value;
    } orientations[] = {
        {"portrait-primary", "portrait", 1},
        {"landscape-primary", "landscape", 0},
        {"portrait-secondary", "reversePortrait", 9},
        {"landscape-secondary", "reverseLandscape", 8},
        {"portrait", "sensorPortrait", 7},
        {"landscape", "sensorLandscape", 6},
        {"any", "fullUser", 13},
        {"natural", "nosensor", 5},
    };
    *name = (struct slice_option){};
    const struct json *word = json_get(config, TEXT("orientation"));
    if (!word)
        return true;
    for (size_t i = 0; i < sizeof orientations / sizeof *orientations; i++) {
        if (word->kind == JSON_STRING && slice_is(word->string, orientations[i].word)) {
            *name = (struct slice_option){true, slice_of(orientations[i].name)};
            if (value)
                *value = orientations[i].value;
            return true;
        }
    }
    *error = format("unsupported app.json orientation {}", json_print(*word));
    return false;
}

bool apk_stage_activity_prepare(struct apk_stage_context *s, struct slice *error) {
    TRY(apk_protocol_routes(&s->config, &s->routes, error));
    TRY(prepare_open_url(s, error));
    TRY(apk_orientation(&s->config, &s->orientation, nullptr, error));
    TRY(apk_validate_protocol(s->plan, s->routes, &s->document, error));
    s->needs_activity = s->orientation.some || s->has_open_url || s->folds || s->picture;
    return true;
}

static bool stage_grants(struct apk_stage_context *s, struct slice *error) {
    // A registered inbound scheme can also be opened directly.
    EACH (route, s->routes)
        slice_set_add(&s->open_url, route->key);
    struct builder src = {};
    put_format(&src, "package exact.android\n\ninternal const val OPENS_URLS = {}\n"
                     "internal val openUrlGrants: Set<String> = setOf(", s->opens_urls);
    EACH (scheme, s->open_url) {
        if (scheme != s->open_url.at)
            put(&src, TEXT(", "));
        TRY(put_literal(&src, *scheme, error));
    }
    put(&src, TEXT(")\n"));
    struct file_error io;
    if (!directory_make(path_join(s->dir, TEXT("url")), &io)) {
        *error = io.text;
        return false;
    }
    return apk_stage_write(s->dir, TEXT("url/OpenUrlGrants.kt"), built(&src), error);
}

#define LAUNCHER_NAME TEXT("android:name=\"exact.android.ExactActivity\"")

static bool launch_attribute(struct slice *manifest, struct slice attribute, struct slice *error) {
    struct slice before, after;
    if (!slice_split_once(*manifest, LAUNCHER_NAME, &before, &after)) {
        *error = TEXT("missing Android launch activity");
        return false;
    }
    *manifest = format("{}{} {}{}", before, LAUNCHER_NAME, attribute, after);
    return true;
}

static bool stage_protocol(struct apk_stage_context *s, struct slice *manifest, struct slice *error) {
    if (!s->routes.count && !s->pushes)
        return true;
    struct builder src = {}, filters = {};
    put(&src, TEXT("package exact.android\n\ninternal fun exactProtocolTemplate(scheme: String): String? = when (scheme) {\n"));
    EACH (route, s->routes) {
        put(&src, TEXT("    "));
        TRY(put_literal(&src, route->key, error));
        put(&src, TEXT(" -> "));
        TRY(put_literal(&src, route->value, error));
        put_byte(&src, '\n');
        put_format(&filters,
                   "            <intent-filter>\n"
                   "                <action android:name=\"android.intent.action.VIEW\" />\n"
                   "                <category android:name=\"android.intent.category.DEFAULT\" />\n"
                   "                <category android:name=\"android.intent.category.BROWSABLE\" />\n"
                   "                <data android:scheme=\"{}\" />\n"
                   "            </intent-filter>\n", route->key);
    }
    put(&src, TEXT("    else -> null\n}\n\ninternal fun exactPushPath(extra: (String) -> String?): String? = "));
    put(&src, s->pushes ? TEXT("extra(\"navigate\")?.takeIf { it.startsWith(\"/\") }\n") : TEXT("null\n"));
    TRY(apk_stage_write(s->dir, TEXT("ExactProtocol.kt"), built(&src), error));

    const struct slice missing = TEXT("Android protocol handlers require one launch activity");
    struct slice start, activity, body, end;
    if (!slice_split_once(*manifest, TEXT("<activity"), &start, &activity)
        || !slice_split_once(activity, TEXT("        </activity>"), &body, &end)
        || slice_contains(end, LAUNCHER_NAME)) {
        *error = missing;
        return false;
    }
    struct builder xml = {};
    put_format(&xml, "{}<activity android:launchMode=\"singleTop\"{}{}        </activity>", start, body, filters);
    if (s->document) {
        // The document shares the launcher's window rules but has no external intent filters.
        struct slice attrs;
        if (!slice_split_once(body, TEXT(">"), &attrs, nullptr)) {
            *error = missing;
            return false;
        }
        attrs = slice_replace(attrs, TEXT("exact.android.ExactActivity"), TEXT("exact.android.ExactDocumentActivity"));
        attrs = slice_replace(attrs, TEXT("android:exported=\"true\""), TEXT("android:exported=\"false\""));
        put_format(&xml, "\n        <activity{} />", attrs);
        TRY(apk_stage_write(s->dir, TEXT("document-activity"), TEXT(""), error));
    }
    put(&xml, end);
    *manifest = built(&xml);
    return true;
}

bool apk_stage_activity_finish(struct apk_stage_context *s, struct slice *manifest, struct slice *error) {
    if (s->picture)
        TRY(launch_attribute(manifest, TEXT("android:supportsPictureInPicture=\"true\""), error));
    if (s->orientation.some) {
        struct slice name = s->orientation.value;
        TRY(launch_attribute(manifest, format("android:screenOrientation=\"{}\"", name), error));
        if (slice_is(name, "nosensor"))
            TRY(apk_stage_write(s->dir, TEXT("natural-orientation"), TEXT(""), error));
    }
    if (s->has_open_url)
        TRY(stage_grants(s, error));
    return stage_protocol(s, manifest, error);
}

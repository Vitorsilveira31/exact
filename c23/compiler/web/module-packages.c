// web/src/modules.rs
#include "module-packages.h"
#include "resources.h"
#include "../base/command.h"

struct slice web_modules_digest(struct slice_slice_map files) {
    struct sha256 hash = sha256_start();
    EACH (file, files) {
        struct u8_x32 digest = sha256(file->value);
        sha256_add(&hash, file->key);
        sha256_add(&hash, TEXT("\0"));
        sha256_add(&hash, (struct slice){(const char *)digest.at, sizeof digest.at});
    }
    struct u8_x32 digest = sha256_finish(&hash);
    return hex_text(digest.at, 6);
}

static bool adapter(struct slice slug, struct slice_slice_map *files) {
    if (slice_is(slug, "auth-session")) {
        static const char auth_session[] = {
#embed "../../../modules/packages/auth-session/web/auth-session.mjs"
        };
        slice_slice_map_put(files, TEXT("auth-session.mjs"),
                            (struct slice){auth_session, sizeof auth_session});
        return true;
    }
    if (slice_is(slug, "background")) {
        static const char background[] = {
#embed "../../../modules/packages/background/web/background.mjs"
        };
        slice_slice_map_put(files, TEXT("background.mjs"), (struct slice){background, sizeof background});
        return true;
    }
    if (slice_is(slug, "clipboard")) {
        static const char clipboard[] = {
#embed "../../../modules/packages/clipboard/web/clipboard.mjs"
        };
        slice_slice_map_put(files, TEXT("clipboard.mjs"), (struct slice){clipboard, sizeof clipboard});
        return true;
    }
    if (slice_is(slug, "contacts")) {
        static const char contacts[] = {
#embed "../../../modules/packages/contacts/web/contacts.mjs"
        };
        slice_slice_map_put(files, TEXT("contacts.mjs"), (struct slice){contacts, sizeof contacts});
        return true;
    }
    if (slice_is(slug, "device")) {
        static const char device[] = {
#embed "../../../modules/packages/device/web/device.mjs"
        };
        slice_slice_map_put(files, TEXT("device.mjs"), (struct slice){device, sizeof device});
        return true;
    }
    if (slice_is(slug, "keyboard")) {
        static const char keyboard[] = {
#embed "../../../modules/packages/keyboard/web/keyboard.mjs"
        };
        slice_slice_map_put(files, TEXT("keyboard.mjs"), (struct slice){keyboard, sizeof keyboard});
        return true;
    }
    if (slice_is(slug, "local-auth")) {
        static const char local_auth[] = {
#embed "../../../modules/packages/local-auth/web/local-auth.mjs"
        };
        slice_slice_map_put(files, TEXT("local-auth.mjs"), (struct slice){local_auth, sizeof local_auth});
        return true;
    }
    if (slice_is(slug, "local-server")) {
        static const char local_server[] = {
#embed "../../../modules/packages/local-server/web/local-server.mjs"
        };
        slice_slice_map_put(files, TEXT("local-server.mjs"),
                            (struct slice){local_server, sizeof local_server});
        return true;
    }
    if (slice_is(slug, "location")) {
        static const char location[] = {
#embed "../../../modules/packages/location/web/location.mjs"
        };
        slice_slice_map_put(files, TEXT("location.mjs"), (struct slice){location, sizeof location});
        return true;
    }
    if (slice_is(slug, "media")) {
        static const char media[] = {
#embed "../../../modules/packages/media/web/media.mjs"
        };
        slice_slice_map_put(files, TEXT("media.mjs"), (struct slice){media, sizeof media});
        static const char audio[] = {
#embed "../../../modules/packages/media/web/audio.mjs"
        };
        slice_slice_map_put(files, TEXT("audio.mjs"), (struct slice){audio, sizeof audio});
        static const char camera[] = {
#embed "../../../modules/packages/media/web/camera.mjs"
        };
        slice_slice_map_put(files, TEXT("camera.mjs"), (struct slice){camera, sizeof camera});
        static const char playback[] = {
#embed "../../../modules/packages/media/web/playback.mjs"
        };
        slice_slice_map_put(files, TEXT("playback.mjs"), (struct slice){playback, sizeof playback});
        return true;
    }
    if (slice_is(slug, "oauth")) {
        static const char oauth[] = {
#embed "../../../modules/packages/oauth/web/oauth.mjs"
        };
        slice_slice_map_put(files, TEXT("oauth.mjs"), (struct slice){oauth, sizeof oauth});
        return true;
    }
    if (slice_is(slug, "passkeys")) {
        static const char passkeys[] = {
#embed "../../../modules/packages/passkeys/web/passkeys.mjs"
        };
        slice_slice_map_put(files, TEXT("passkeys.mjs"), (struct slice){passkeys, sizeof passkeys});
        return true;
    }
    if (slice_is(slug, "photos")) {
        static const char photos[] = {
#embed "../../../modules/packages/photos/web/photos.mjs"
        };
        slice_slice_map_put(files, TEXT("photos.mjs"), (struct slice){photos, sizeof photos});
        return true;
    }
    if (slice_is(slug, "sign-in")) {
        static const char sign_in[] = {
#embed "../../../modules/packages/sign-in/web/sign-in.mjs"
        };
        slice_slice_map_put(files, TEXT("sign-in.mjs"), (struct slice){sign_in, sizeof sign_in});
        static const char apple[] = {
#embed "../../../modules/packages/sign-in/web/apple.mjs"
        };
        slice_slice_map_put(files, TEXT("apple.mjs"), (struct slice){apple, sizeof apple});
        static const char google[] = {
#embed "../../../modules/packages/sign-in/web/google.mjs"
        };
        slice_slice_map_put(files, TEXT("google.mjs"), (struct slice){google, sizeof google});
        return true;
    }
    if (slice_is(slug, "webview")) {
        static const char webview[] = {
#embed "../../../modules/packages/webview/web/webview.mjs"
        };
        slice_slice_map_put(files, TEXT("webview.mjs"), (struct slice){webview, sizeof webview});
        return true;
    }
    if (slice_is(slug, "notifications")) {
        static const char notifications[] = {
#embed "../../../modules/packages/notifications/web/notifications.mjs"
        };
        slice_slice_map_put(files, TEXT("notifications.mjs"),
                            (struct slice){notifications, sizeof notifications});
        static const char badge[] = {
#embed "../../../modules/packages/notifications/web/badge.mjs"
        };
        slice_slice_map_put(files, TEXT("badge.mjs"), (struct slice){badge, sizeof badge});
        static const char push[] = {
#embed "../../../modules/packages/notifications/web/push.mjs"
        };
        slice_slice_map_put(files, TEXT("push.mjs"), (struct slice){push, sizeof push});
        return true;
    }
    return false;
}

static struct slice_set reached(const struct plan *plan, struct slice package, struct slice_set *operations) {
    struct slice_set slices = {};
    EACH (row, plan->modules) {
        if (!slice_equal(plan_str(plan, row->package), package))
            continue;
        struct slice request, slice, digest;
        if (slice_strip_prefix(plan_str(plan, row->request), TEXT("schema:"), &request)
            && slice_split_once(request, TEXT(":"), &slice, &digest))
            slice_set_add(&slices, slice);
        slice_set_add(operations, plan_str(plan, row->declared));
    }
    return slices;
}

static bool notifications(struct web_projection *context, struct slice_set slices, struct slice_slice_map raw,
                          struct slice_slice_map *files, struct slice *entry, struct slice *error) {
    bool local = slice_set_has(slices, TEXT("local"));
    bool push = slice_set_has(slices, TEXT("push"));
    bool events = slice_set_has(slices, TEXT("events"));
    if (local)
        slice_slice_map_put(files, *entry, *slice_slice_map_get(raw, *entry));
    if (push) {
        static const char worker[] = {
#embed "../../../modules/packages/notifications/web/push-worker.js"
        };
        slice_slice_map_put(&context->assets.files, TEXT("exact-pkg/notifications/push-worker.js"),
                            (struct slice){worker, sizeof worker});
    }
    if (push || events) {
        *entry = TEXT("push.mjs");
        struct slice source = *slice_slice_map_get(raw, *entry);
        TRY(web_alternative(&source, TEXT("local"), local, error));
        TRY(web_alternative(&source, TEXT("push"), push, error));
        TRY(web_alternative(&source, TEXT("events"), events, error));
        slice_slice_map_put(files, *entry, source);
    }
    if (slice_set_has(slices, TEXT("badge"))) {
        struct slice badge = TEXT("badge.mjs");
        slice_slice_map_put(files, badge, *slice_slice_map_get(raw, badge));
        if (local || push || events) {
            struct slice join =
                format("import {{implementation as badge}} from \"./badge.mjs\";\n"
                       "import {{implementation as rest}} from \"./{}\";\n"
                       "export const implementation = context => ({{...rest(context), ...badge()}});\n",
                       *entry);
            *entry = TEXT("both.mjs");
            slice_slice_map_put(files, *entry, join);
        } else {
            *entry = badge;
        }
    }
    return true;
}

bool web_standard_provider(struct web_projection *context, struct slice package, struct slice extension,
                           struct slice_slice_map *interfaces, struct slice *path, struct slice *error) {
    struct slice slug;
    if (!slice_strip_prefix(package, TEXT("@exact/"), &slug))
        slug = slice_starts(package, TEXT("@")) ? package : extension;
    struct slice_slice_map raw = {}, files = {};
    if (!adapter(slug, &raw)) {
        *path = (struct slice){};
        return web_interface_provider(context, package, extension, interfaces, error);
    }
    struct slice_set calls = {};
    struct slice_set slices = reached(context->plan, package, &calls);
    struct slice entry = format("{}.mjs", slug);
    if (slice_is(slug, "notifications")) {
        TRY(notifications(context, slices, raw, &files, &entry, error));
    } else {
        if (slices.count == 1) {
            struct slice single = format("{}.mjs", slices.at[0]);
            if (slice_slice_map_has(raw, single) && !slice_equal(single, entry)) {
                entry = single;
                struct slice bytes = *slice_slice_map_get(raw, single);
                raw = (struct slice_slice_map){};
                slice_slice_map_put(&raw, single, bytes);
            }
        }
        EACH (file, raw) {
            struct slice source = file->value;
            if (slice_is(slug, "media")) {
                bool playback = slice_set_has(calls, TEXT("playbackLevel"));
                if (!playback && slice_is(file->key, "playback.mjs"))
                    continue;
                TRY(web_alternative(&source, TEXT("levels"), slice_set_has(calls, TEXT("audioLevel")),
                                    error));
                TRY(web_alternative(&source, TEXT("playback"), playback, error));
            } else if (slice_is(slug, "clipboard")) {
                bool html = slice_set_has(calls, TEXT("writeHtml"));
                bool link = slice_set_has(calls, TEXT("writeUrl"));
                TRY(web_alternative(&source, TEXT("markup"), html || link, error));
                TRY(web_alternative(&source, TEXT("html"), html, error));
                TRY(web_alternative(&source, TEXT("link"), link, error));
            }
            slice_slice_map_put(&files, file->key, source);
        }
    }
    if (!slice_slice_map_has(files, entry)) {
        *error = format("Missing web entry for package {}", package);
        return false;
    }
    if (slice_is(slug, "auth-session") || slice_is(slug, "oauth")) {
        static const char callback[] = {
#embed "../../../modules/web/auth-callback.html"
        };
        static const char script[] = {
#embed "../../../modules/web/auth-callback.js"
        };
        slice_slice_map_put(&context->assets.files, TEXT(".exact/auth/callback"),
                            (struct slice){callback, sizeof callback});
        slice_slice_map_put(&context->assets.files, TEXT(".exact/auth/callback.js"),
                            (struct slice){script, sizeof script});
    }
    struct slice directory = format("exact-pkg/{}/{}/", slug, web_modules_digest(files));
    EACH (file, files)
        slice_slice_map_put(&context->assets.files, format("{}{}", directory, file->key), file->value);
    *path = format("{}{}", directory, entry);
    return true;
}

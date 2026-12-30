// host/macos/src/plist.rs and menu_titles.rs
#include "macos.h"
#include "../core-link/core-link.h"

static void escape(struct builder *out, struct slice s) {
    for (uint32_t i = 0; i < s.length; ++i)
        switch (s.at[i]) {
        case '&':
            put_text(out, "&amp;");
            break;
        case '<':
            put_text(out, "&lt;");
            break;
        case '>':
            put_text(out, "&gt;");
            break;
        case '"':
            put_text(out, "&quot;");
            break;
        case '\'':
            put_text(out, "&apos;");
            break;
        default:
            put_byte(out, s.at[i]);
            break;
        }
}

static void string_entry(struct builder *xml, struct slice key, struct slice text) {
    put_text(xml, "  <key>");
    escape(xml, key);
    put_text(xml, "</key>\n  <string>");
    escape(xml, text);
    put_text(xml, "</string>\n");
}

static void info_value(struct builder *xml, struct json value);
static void write_info_keys(struct builder *xml, struct slice_json_map keys, bool line_break) {
    EACH (entry, keys) {
        put_text(xml, "<key>");
        escape(xml, entry->key);
        put_text(xml, "</key>");
        info_value(xml, entry->value);
        if (line_break)
            put_byte(xml, '\n');
    }
}

static void info_value(struct builder *xml, struct json value) {
    switch (value.kind) {
    case JSON_BOOL:
        put_text(xml, value.boolean ? "<true/>" : "<false/>");
        break;
    case JSON_SIGNED:
    case JSON_UNSIGNED:
        put_text(xml, "<integer>");
        json_put(xml, value);
        put_text(xml, "</integer>");
        break;
    case JSON_DOUBLE:
        put_text(xml, "<real>");
        json_put(xml, value);
        put_text(xml, "</real>");
        break;
    case JSON_STRING:
        put_text(xml, "<string>");
        escape(xml, value.string);
        put_text(xml, "</string>");
        break;
    case JSON_OBJECT:
        put_text(xml, "<dict>");
        write_info_keys(xml, value.object, false);
        put_text(xml, "</dict>");
        break;
    case JSON_ARRAY:
        put_text(xml, "<array>");
        EACH (item, value.array)
            info_value(xml, *item);
        put_text(xml, "</array>");
        break;
    case JSON_NULL:
        UNREACHABLE("a validated plist key cannot contain null");
    }
}

static bool translated(struct slice language) {
    struct slice primary = language;
    slice_split_once(language, TEXT("-"), &primary, nullptr);
    return slice_is_ignore_case(primary, "ja");
}

static void menu_titles(struct builder *xml, struct slice key, struct slice lang) {
    if (!translated(lang))
        return;
    static const char *const titles[][2] = {
        {"File", "ファイル"},
        {"Edit", "編集"},
        {"View", "表示"},
        {"Go", "移動"},
        {"Window", "ウインドウ"},
        {"Help", "ヘルプ"},
        {"Settings…", "設定…"},
        {"Services", "サービス"},
        {"Hide %@", "%@を非表示"},
        {"Hide Others", "ほかを非表示"},
        {"Show All", "すべてを表示"},
        {"Quit %@", "%@を終了"},
        {"Open…", "開く…"},
        {"New Document from Selection", "選択部分から新規書類"},
        {"Save", "保存"},
        {"Save As…", "別名で保存…"},
        {"Undo", "取り消す"},
        {"Redo", "やり直す"},
        {"Cut", "カット"},
        {"Copy", "コピー"},
        {"Paste", "ペースト"},
        {"Paste and Match Style", "ペーストしてスタイルを合わせる"},
        {"Delete", "削除"},
        {"Select All", "すべてを選択"},
        {"Copy Link", "リンクをコピー"},
        {"Copy Email Address", "メールアドレスをコピー"},
        {"Show Sidebar", "サイドバーを表示"},
        {"Hide Sidebar", "サイドバーを非表示"},
        {"Table View", "表で表示"},
        {"Focus Editor", "エディタに移動"},
        {"Reset Pane Widths", "パネルの幅をリセット"},
        {"Close", "閉じる"},
        {"Minimize", "しまう"},
    };
    put_text(xml, "  <key>");
    escape(xml, key);
    put_text(xml, "</key>\n  <dict>\n");
    for (uint32_t i = 0; i < sizeof titles / sizeof *titles; ++i)
        string_entry(xml, slice_of(titles[i][0]), slice_of(titles[i][1]));
    put_text(xml, "  </dict>\n");
}

static void item_string(struct builder *xml, struct slice text) {
    put_text(xml, "    <string>");
    escape(xml, text);
    put_text(xml, "</string>\n");
}

static bool plan_keys(struct builder *xml, const struct plan *plan, const struct macos_plist_options *options,
                      struct slice lang, struct slice *error) {
    if (options->framed_digest.some)
        put_format(xml, "  <key>ExactPlanSHA256</key><string>{}</string>\n", options->framed_digest.value);
    if (options->icon)
        string_entry(xml, TEXT("CFBundleIconFile"), TEXT("ExactAppIcon.icns"));
    if (options->callbacks.count) {
        put_text(xml, "  <key>ExactAuthenticationSchemes</key><array>\n");
        EACH (scheme, options->callbacks)
            item_string(xml, *scheme);
        put_text(xml, "  </array>\n");
    }
    if (plan) {
        struct u32_x2_option accent = style_fixed_role_pair(plan, TEXT("AccentColor"));
        if (accent.some)
            put_format(
                xml,
                "  <key>ExactAccentColor</key><array><integer>{}</integer><integer>{}</integer></array>\n",
                accent.value.at[0], accent.value.at[1]);
    }
    EACH (purpose, options->purposes)
        string_entry(xml, purpose->key, purpose->value);
    if (plan)
        EACH (binding, plan->bindings) {
            if (binding->kind != BINDING_KIND_PROP)
                continue;
            struct slice key;
            switch (binding->id) {
            case GENERATED_PROP_ID_MENU_KEYS:
                key = TEXT("ExactMenuKeys");
                break;
            case GENERATED_PROP_ID_MENU_REMOVE:
                key = TEXT("ExactMenuRemove");
                break;
            default:
                continue;
            }
            struct slice_option text = native_tables_literal_string(plan, binding->expr);
            if (!text.some) {
                *error = format("{} requires a literal", key);
                return false;
            }
            if (text.value.length)
                string_entry(xml, key, text.value);
        }
    if (!plan || plan->locales.count < 2) {
        menu_titles(xml, TEXT("ExactMenuTitles"), lang);
        return true;
    }
    bool has_translations = false;
    EACH (table, plan->locales)
        has_translations |= translated(plan_str(plan, table->name));
    if (!has_translations)
        return true;
    put_text(xml, "  <key>ExactMenuTables</key>\n  <array>\n");
    EACH (table, plan->locales)
        item_string(xml, plan_str(plan, table->name));
    put_text(xml, "  </array>\n  <key>ExactMenuTitles</key>\n  <dict>\n");
    EACH (table, plan->locales) {
        struct slice name = plan_str(plan, table->name);
        menu_titles(xml, name, name);
    }
    put_text(xml, "  </dict>\n");
    if (plan_chooses_locale(plan))
        string_entry(xml, TEXT("ExactLanguageChoice"), plan->app_id);
    return true;
}

static void documents(struct builder *xml, const struct macos_app_config *c) {
    if (c->workspace.some) {
        string_entry(xml, TEXT("ExactWorkspace"), c->workspace.value);
        put_text(
            xml,
            "  <key>CFBundleDocumentTypes</key>\n  <array>\n    <dict>\n"
            "      <key>CFBundleTypeName</key>\n      <string>UTF-8 Text</string>\n"
            "      <key>CFBundleTypeRole</key>\n      <string>Editor</string>\n"
            "      <key>LSHandlerRank</key>\n      <string>Alternate</string>\n"
            "      <key>NSDocumentClass</key>\n      <string>ExactTextDocument</string>\n"
            "      <key>LSItemContentTypes</key>\n"
            "      "
            "<array><string>public.plain-text</string><string>net.daringfireball.markdown</string></array>\n"
            "    </dict>\n  </array>\n");
    }
    if (c->document.kind == JSON_OBJECT) {
        const struct json *d = &c->document;
        put_text(xml, "  <key>UTExportedTypeDeclarations</key>\n  <array><dict>\n");
        string_entry(xml, TEXT("UTTypeIdentifier"), json_member(d, TEXT("type")).string);
        string_entry(xml, TEXT("UTTypeDescription"), json_member(d, TEXT("name")).string);
        put_text(xml, "  <key>UTTypeConformsTo</key>\n  <array><string>com.apple.package</string></array>\n"
                      "  <key>UTTypeTagSpecification</key>\n  "
                      "<dict><key>public.filename-extension</key><array><string>");
        escape(xml, json_member(d, TEXT("extension")).string);
        put_text(xml, "</string></array></dict>\n  </dict></array>\n");
    }
}

static void languages(struct builder *xml, const struct macos_app_config *c,
                      const struct macos_plist_options *options, bool for_plan) {
    struct slice_json_map keys = slice_json_map_clone(c->info_keys);
    if (options->service_types.count) {
        struct slice_set types = {};
        EACH (type, options->service_types)
            slice_set_add(&types, *type);
        struct slice key = TEXT("NSBonjourServices");
        const struct json *own = slice_json_map_get(keys, key);
        if (own && own->kind == JSON_ARRAY)
            EACH (type, own->array)
                if (type->kind == JSON_STRING)
                    slice_set_add(&types, type->string);
        slice_json_map_put(&keys, key, json_texts((struct slice_list){types.at, types.count, 0}));
    }
    struct slice_list languages = options->languages;
    struct json listed;
    if (for_plan && slice_json_map_remove(&keys, TEXT("CFBundleLocalizations"), &listed)) {
        languages = (struct slice_list){};
        EACH (tag, listed.array)
            PUSH(&languages, tag->string);
    }
    if (languages.count) {
        struct json tags = OBJECT({TEXT("CFBundleDevelopmentRegion"), json_text(languages.at[0])},
                                  {TEXT("CFBundleLocalizations"), json_texts(languages)});
        write_info_keys(xml, tags.object, true);
    } else
        string_entry(xml, TEXT("CFBundleDevelopmentRegion"), c->lang);
    write_info_keys(xml, keys, true);
}

bool macos_render_info_plist(const struct macos_app_config *c, const struct plan *plan,
                             const struct macos_plist_options *options, struct slice *out,
                             struct slice *error) {
    TRY(macos_validate_config(c, error));
    struct builder xml = {};
    put_text(&xml, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                   "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" "
                   "\"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
                   "<plist version=\"1.0\">\n<dict>\n");
    string_entry(&xml, TEXT("CFBundleDisplayName"), c->name);
    string_entry(&xml, TEXT("CFBundleExecutable"), macos_executable_name(c));
    string_entry(&xml, TEXT("CFBundleIdentifier"), c->bundle_id);
    string_entry(&xml, TEXT("CFBundleInfoDictionaryVersion"), TEXT("6.0"));
    string_entry(&xml, TEXT("CFBundleName"), c->name);
    string_entry(&xml, TEXT("CFBundlePackageType"), TEXT("APPL"));
    string_entry(&xml, TEXT("CFBundleShortVersionString"), c->version);
    string_entry(&xml, TEXT("CFBundleVersion"), c->build_number);
    string_entry(&xml, TEXT("LSMinimumSystemVersion"), c->minimum_os);
    put_text(&xml, "  <key>NSHighResolutionCapable</key>\n  <true/>\n");
    string_entry(&xml, TEXT("NSPrincipalClass"), TEXT("NSApplication"));
    if (c->accessory)
        put_text(&xml, "  <key>LSUIElement</key>\n  <true/>\n");
    if (c->explicit_otp_autofill)
        put_text(&xml, "  <key>NSAutoFillRequiresTextContentTypeForOneTimeCodeOnMac</key>\n  <true/>\n");
    if (options->fonts)
        string_entry(&xml, TEXT("ATSApplicationFontsPath"), TEXT("assets/fonts"));
    documents(&xml, c);
    if (c->url_schemes.count) {
        put_text(&xml, "  <key>CFBundleURLTypes</key>\n  <array>\n    <dict>\n      "
                       "<key>CFBundleURLName</key>\n      <string>");
        escape(&xml, c->bundle_id);
        put_text(&xml, "</string>\n      <key>CFBundleURLSchemes</key>\n      <array>\n");
        EACH (scheme, c->url_schemes) {
            put_text(&xml, "    ");
            item_string(&xml, *scheme);
        }
        put_text(&xml, "      </array>\n    </dict>\n  </array>\n");
    }
    TRY(plan_keys(&xml, plan, options, c->lang, error));
    if (c->allows_arbitrary_loads || c->allows_local_networking)
        put_format(&xml, "<key>NSAppTransportSecurity</key><dict><key>{}</key><true/></dict>",
                   c->allows_arbitrary_loads ? "NSAllowsArbitraryLoads" : "NSAllowsLocalNetworking");
    languages(&xml, c, options, plan != nullptr);
    string_entry(&xml, TEXT("ExactStartURL"), c->start_url);
    put_text(&xml, "  <key>ExactWindow</key>\n  <dict>\n");
    const struct macos_window *w = &c->window;
    if (w->keep_running)
        put_text(&xml, "    <key>keepRunning</key>\n    <true/>\n");
    if (w->compact_toolbar)
        put_text(&xml, "    <key>compactToolbar</key>\n    <true/>\n");
    if (w->hidden_title)
        put_text(&xml, "    <key>hiddenTitle</key>\n    <true/>\n");
    if (w->background.some)
        put_format(
            &xml,
            "    <key>background</key>\n    <array><integer>{}</integer><integer>{}</integer></array>\n",
            w->background.value.at[0], w->background.value.at[1]);
    const double values[] = {w->width, w->height, w->min_width, w->min_height};
    const char *names[] = {"width", "height", "minWidth", "minHeight"};
    for (uint32_t i = 0; i < 4; ++i)
        put_format(&xml, "    <key>{}</key>\n    <real>{}</real>\n", names[i], values[i]);
    put_text(&xml, "  </dict>\n</dict>\n</plist>\n");
    *out = built(&xml);
    return true;
}

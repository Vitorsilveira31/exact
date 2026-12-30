// Embedded worlds in web/game/build.mjs and game/web/build.mjs.
#include "game.h"
#include "projection.h"
#include "publish.h"
#include "../base/command.h"
#include "../filesystem/directory.h"

static bool refuse(struct slice *error, struct slice text) {
    *error = text;
    return false;
}

static struct slice setting(const char *name, struct slice fallback) {
    struct slice_option value = environment(slice_of(name));
    return value.some && value.value.length ? value.value : fallback;
}

static struct slice fixture(bool plant, bool development) {
    if (development) {
#ifdef EXACT_GAME_PLANT_LIFE_WASM_DEV
        if (plant) {
            static const char bytes[] = {
#embed EXACT_GAME_PLANT_LIFE_WASM_DEV
            };
            return (struct slice){bytes, sizeof bytes};
        }
#endif
#ifdef EXACT_GAME_VECTOR_SWARM_WASM_DEV
        if (!plant) {
            static const char bytes[] = {
#embed EXACT_GAME_VECTOR_SWARM_WASM_DEV
            };
            return (struct slice){bytes, sizeof bytes};
        }
#endif
        return TEXT("");
    }
#ifdef EXACT_GAME_PLANT_LIFE_WASM
    if (plant) {
        static const char bytes[] = {
#embed EXACT_GAME_PLANT_LIFE_WASM
        };
        return (struct slice){bytes, sizeof bytes};
    }
#endif
#ifdef EXACT_GAME_VECTOR_SWARM_WASM
    if (!plant) {
        static const char bytes[] = {
#embed EXACT_GAME_VECTOR_SWARM_WASM
        };
        return (struct slice){bytes, sizeof bytes};
    }
#endif
    (void)plant;
    return TEXT("");
}

static struct slice looks(void) {
#ifdef EXACT_GAME_PLANT_LIFE_LOOKS
    static const char rows[] = {
#embed EXACT_GAME_PLANT_LIFE_LOOKS
    };
    return (struct slice){rows, sizeof rows};
#else
    return TEXT("");
#endif
}

static struct slice mixer(void) {
#ifdef EXACT_GAME_PLANT_LIFE_MIXER
    static const char bytes[] = {
#embed EXACT_GAME_PLANT_LIFE_MIXER
    };
    return (struct slice){bytes, sizeof bytes};
#else
    return TEXT("");
#endif
}

static bool io_error(struct slice *error, struct slice path, struct file_error failure) {
    return refuse(error, format("{}: {}", path, failure.text));
}

static bool write_bytes(struct slice path, struct slice data, struct slice *error) {
    struct file_error io;
    return file_write(path, bytes_of_text(data), &io) || io_error(error, path, io);
}

static bool copy_asset(const struct directory *root, struct slice name, struct slice out, struct slice *error) {
    struct file_error io;
    struct u8_list bytes;
    if (!directory_read(root, name, &bytes, &io))
        return io_error(error, name, io);
    return write_bytes(path_join(out, name), text_of_bytes(bytes), error);
}

static bool copy_records(const struct directory *root, struct slice path, struct slice out, struct slice *error) {
    struct directory_entry_list files;
    struct file_error io;
    if (!directory_make(out, &io) || !directory_entries(path, &files, &io))
        return io_error(error, path, io);
    if (!files.count)
        return refuse(error, TEXT("Empty Plant Life record directory"));
    EACH (entry, files) {
        struct slice name = entry->name;
        if (entry->kind != FILE_REGULAR || name.length != 16)
            return refuse(error, format("Invalid Plant Life record: {}", name));
        for (uint32_t i = 0; i < name.length; i++) {
            char c = name.at[i];
            if (!is_ascii_digit(c) && !(c >= 'a' && c <= 'f'))
                return refuse(error, format("Invalid Plant Life record: {}", name));
        }
        TRY(copy_asset(root, name, out, error));
    }
    return true;
}

static bool assets(struct slice out, struct slice *error) {
#ifdef EXACT_GAME_PLANT_LIFE_ASSETS
    struct slice configured = TEXT(EXACT_GAME_PLANT_LIFE_ASSETS);
#else
    struct slice configured = {};
#endif
    struct slice path = setting("EXACT_GAME_PLANT_LIFE_ASSETS", configured);
    if (!path.length)
        return refuse(error, TEXT("Set EXACT_GAME_PLANT_LIFE_ASSETS to the Web assets directory"));
    struct directory root, records;
    struct file_error io;
    if (!path_canonical(path, &path, &io))
        return io_error(error, path, io);
    if (!directory_make(out, &io) || !directory_root(path, false, &root, &io))
        return io_error(error, path, io);
    bool ok = copy_asset(&root, TEXT("catalogue"), out, error)
              && copy_asset(&root, TEXT("catalogue.paths"), out, error)
              && copy_asset(&root, TEXT("facts"), out, error);
    if (ok && path_exists(path_join(path, TEXT("model-clips"))))
        ok = copy_asset(&root, TEXT("model-clips"), out, error);
    if (ok && !directory_child(&root, TEXT("records"), false, &records, &io))
        ok = io_error(error, path, io);
    file_close(root.value);
    if (!ok)
        return false;
    ok = copy_records(&records, path_join(path, TEXT("records")), path_join(out, TEXT("records")), error);
    file_close(records.value);
    return ok;
}

// Use the page builder's own module graph, capability gates, minifier, and release checks.
// All paths and schema values travel as JSON on stdin. The bundler inspects the Wasm
// module's imports and exports without instantiating it.
static const char bundle[] =
    "import * as b from './game/web/build.mjs';"
    "import {contractWebApp} from './web/game/build.mjs';"
    "import {readFile,writeFile,stat,mkdir} from 'node:fs/promises';"
    "import assert from 'node:assert/strict';"
    "const p=await Bun.stdin.json(),dev=p.development,app=contractWebApp(p.app),world=p.stage+'/world';"
    "const game=await b.selectGame(['--game',p.page]);"
    "const read=f=>readFile(f,'utf8'),write=(f,body)=>writeFile(world+'/'+f,body);"
    "const wasm=await readFile(world+'/fixture.wasm'),compiled=await WebAssembly.compile(wasm);"
    "const exports=WebAssembly.Module.exports(compiled).map(e=>e.name);"
    "const heard=b.assertHeard(game.name,p.names,exports);"
    "assert.equal(heard,p.sounds!==null);"
    "b.assertBridgeExports(exports);b.assertContentExports(game,exports,dev);"
    "if(!dev){b.assertNoDevelopmentLooks(wasm);b.assertNoRefusalSentences(wasm);}"
    "b.assertStoreLinks(game,exports,[]);"
    "for(const name of ['bridge_new','bridge_take','bridge_history',...(heard?['sound_new']:[])])"
    " assert(exports.includes(name),'Missing Wasm export '+name);"
    "for(const i of WebAssembly.Module.imports(compiled))"
    " assert(game.osText&&i.module==='exact_os_text'&&i.kind==='function'&&"
    " ['shape_line','rasterize_glyph'].includes(i.name),'Unexpected Wasm import '+i.name);"
    "const messages=b.protocolOf(await Bun.file('game/web/messages.json').json(),"
    " ['bridge',...(heard?['sound']:[]),...(game.away?['away']:[]),"
    " ...(dev?['frames','development']:[]),...(dev&&game.looks?['looks']:[])]);"
    "const s=p.sources;"
    "s['./protocol.mjs']='export const messages = '+JSON.stringify(messages)+';';"
    "s['./schema.mjs']=p.schema;"
    "s['./embed.mjs']=b.embedSource(s['./embed.mjs'],game.embed.command,p.messagesIn,true,dev);"
    "s['./host.mjs']=s['./host.mjs'].replace('/* BRIDGE_IMPORTS */',b.bridgeImports(p.schema));"
    "s['./worker-wire.mjs']=b.wireMode(s['./wire.mjs'],false);"
    "s['./bridge-read.mjs']=b.wireMode(s['./wire.mjs'],true);"
    "s['./wire.mjs']='const BRIDGE = true;\\n'+s['./wire.mjs'];"
    "const ring=s['./ring/ring.mjs'];"
    "s['./ring/ring.mjs']=(dev?ring:b.stripRingFixture(ring)).replaceAll('EXACT_GPU_TIMESTAMPS',String(dev));"
    "b.gateSeams(s,{...game,frameRate:dev,looks:dev&&game.looks},heard,!!game.assets,true,exports.includes('pipeline_hints'));"
    "const files=['fixture.wasm','index.html',...(dev&&game.looks?['looks']:[]),'embed.html'];"
    "await write('index.html',b.startEarly(await read(game.dir+'/'+game.html)));"
    "await write('embed.html',await read(game.dir+'/'+game.embed.html));"
    "if(dev){"
    " await mkdir(world+'/ring/shared',{recursive:true});"
    " for(const [id,code] of Object.entries(s)){const f=id.slice(2);await write(f,b.marked(code));files.push(f);}"
    " b.assertUnbundledDev(files,['schema.mjs','frames.mjs','protocol.mjs','host.mjs','worker.mjs',"
    " 'refusal.mjs','wire.mjs','record.mjs','ring/ring.mjs','ring/command-reader.mjs','ring/reply-schema.mjs',"
    " 'ring/shared/replies.mjs','worker-wire.mjs','bridge-read.mjs','embed.mjs','plain.mjs',"
    " ...(game.store?['store.mjs']:[]),...(heard?['sound.mjs','sound-worker.mjs','worklet.mjs']:[]),"
    " ...(game.assets?['assets.mjs']:[]),...(game.osText?['os-text.mjs']:[])]);"
    "}else{"
    "const scripts=await b.bundleScripts(s,{embed:true,heard,minify:true});"
    "const chunks=new Map();"
    "for(const {chunks:rows} of scripts)for(const {file,code} of rows){"
    " assert(/^[a-zA-Z0-9_.-]+[.]mjs$/.test(file));"
    " b.assertMinifiedJs(file,code,rows.map(c=>c.file));"
    " if(chunks.has(file)){assert.equal(chunks.get(file),code);continue;}"
    " chunks.set(file,code);await write(file,code);files.push(file);}"
    "b.assertNoCheckOnly(exports,[...chunks.values()].join('\\n'));"
    "b.assertWorkerWasmUrl(scripts[1].main.code,false);"
    "b.assertDeliveryPreserved(...scripts.map(x=>x.chunks.map(c=>c.code).join('\\n')).slice(0,2),messages,"
    " ['open'],['bindEncoder','encodeWire','decodeReplies','decodeReport','encode','input','argumentsShape','seed'],"
    " {bridge:true});}"
    "const refusals={};"
    "for(const [f,n] of b.refusalSources(game,dev))Object.assign(refusals,b.refusalTable(await read(f),n));"
    "if(heard){refusals.names=p.sounds;files.push('mixer.wasm');"
    " const mixer=await WebAssembly.compile(await readFile(world+'/mixer.wasm'));"
    " assert.deepEqual(WebAssembly.Module.imports(mixer),[]);}"
    "await write('refusals.json',JSON.stringify(refusals));"
    "const assets=game.assets?await b.runtimeAssets(world):[];"
    "const manifest={files:[...files,'names.json','refusals.json','bridge.json',...assets],"
    " recordBytes:262144,packetBytes:65536,...b.bridgeSchema(p),command:game.embed.command};"
    "await write('bridge.json',JSON.stringify(manifest)+'\\n');files.push('bridge.json');"
    "const measure=b.pageReader(world),rows=await Promise.all(files.map(measure));"
    "const total={raw:0,gzip:0,brotli:0};for(const k in total)for(const r of rows)total[k]+=r[k];"
    "const meta={directory:null,game:game.name,profile:dev?'debug':'release',toolchain:{name:'C23',version:p.compiler},"
    " optimizer:dev?null:p.optimizer,files:rows,total,onRefusal:await measure('refusals.json'),"
    " compressor:'Bun '+Bun.version+' gzipSync and brotliCompressSync defaults',"
    " ceiling:game.ceiling,within:total.brotli<=game.ceiling,shaders:game.shaders};"
    "if(assets.length){const rows=await Promise.all(assets.map(async file=>({file,raw:(await stat(world+'/'+file)).size})));"
    " meta.assets={files:rows,raw:rows.reduce((n,r)=>n+r.raw,0)};}"
    "await b.verifyByteTable(world,meta,measure);"
    "await write('bytes.json',JSON.stringify(meta,null,2)+'\\n');"
    "await writeFile(p.stage+'/world-boot.mjs',app.renderWorldBoot());"
    "app.verifyCombinedDist(p.stage,{development:dev});";

// The command and frame hooks are authored in the page builder, outside the
// deliverable modules. Pick up their templates only for a development worker.
static bool development_sources(struct slice root, struct json *out, struct slice *error) {
    struct slice text, frames, rest, hook, tail;
    struct file_error io;
    if (!file_read_text(path_join(root, TEXT("game/dev/frames.mjs")), &frames, &io))
        return io_error(error, TEXT("game/dev/frames.mjs"), io);
    json_set(out, TEXT("./frames.mjs"), json_text(frames));
    if (!file_read_text(path_join(root, TEXT("game/web/build.mjs")), &text, &io))
        return io_error(error, TEXT("game/web/build.mjs"), io);
    struct json *host = json_get(out, TEXT("./host.mjs"));
    struct json *worker = json_get(out, TEXT("./worker.mjs"));
    const struct slice missing = TEXT("Missing Web game development hooks in game/web/build.mjs");
    if (!host || !worker || !slice_split_once(text, TEXT(".replace('    firstFrame:', \""), &tail, &rest)
        || !slice_split_once(rest, TEXT("\");"), &hook, &tail)
        || !slice_contains(host->string, TEXT("    firstFrame:")))
        return refuse(error, missing);
    host->string = slice_replace(host->string, TEXT("    firstFrame:"), slice_replace(hook, TEXT("\\n"), TEXT("\n")));
    struct slice marker = TEXT("  if (LOOKS && data.type === 'looks')");
    if (!slice_split_once(tail, TEXT(".replace(\"  if (LOOKS && data.type === 'looks')\", `"), &text, &rest)
        || !slice_split_once(rest, TEXT("`);"), &hook, &tail) || !slice_contains(worker->string, marker))
        return refuse(error, missing);
    worker->string = format("import {{ frameMeter }} from './frames.mjs';\n{}", slice_replace(worker->string, marker, hook));
    return true;
}

static bool sources(bool plant, bool development, struct slice root, struct json *out, struct slice *error) {
    static const char *const modules[] = {"host", "worker", "record", "wire", "refusal", "embed", "plain",
                                        "ring/ring", "ring/command-reader", "ring/reply-schema",
                                        "ring/shared/replies", "os-text", "sound", "sound-worker",
                                        "worklet", "store", "assets"};
    struct file_error io;
    for (size_t i = 0; i < sizeof modules / sizeof *modules; i++) {
        struct slice name = slice_of(modules[i]);
        if (plant ? slice_is(name, "os-text") : slice_in(name, "sound", "sound-worker", "worklet", "store", "assets"))
            continue;
        struct slice dir = slice_starts(name, TEXT("ring/")) ? TEXT("gpu") : TEXT("game/web");
        struct slice path = slice_is(name, "ring/shared/replies") ? TEXT("gpu/web/shared/replies.mjs")
                                                                  : format("{}/{}.mjs", dir, name);
        struct slice code;
        if (!file_read_text(path_join(root, path), &code, &io))
            return io_error(error, path, io);
        if (slice_is(name, "worker")) {
            code = slice_replace(code, TEXT("OMITTED_PUBLICATIONS"), TEXT("[]"));
            code = slice_replace(code, TEXT("from './wire.mjs'"), TEXT("from './worker-wire.mjs'"));
            code = slice_replace(code, TEXT("/* BRIDGE_IMPORTS */"),
                                 TEXT("import { decode } from './bridge-read.mjs'; "
                                      "import { messagesIn } from './schema.mjs';"));
        }
        if (slice_is(name, "ring/command-reader")) {
            code = slice_replace(code, TEXT("EXACT_GPU_MIPS"), plant || development ? TEXT("true") : TEXT("false"));
            code = slice_replace(code, TEXT("EXACT_GPU_COMPUTE"), TEXT("true"));
        }
        json_set(out, format("./{}.mjs", name), json_text(code));
    }
    return !development || development_sources(root, out, error);
}

static bool compile_world(struct slice app, struct slice stage, bool plant, bool development, struct slice *error) {
    struct slice root = setting("EXACT_GAME_ROOT", root_sdk_root());
    struct slice bun = setting("EXACT_GAME_BUN", TEXT("bun"));
    struct slice page = plant ? TEXT("plant-life-contract-web") : TEXT("vector-swarm-contract-web");
    struct slice world = path_join(stage, TEXT("world"));
    struct slice bridge = TEXT("web/game/world-bridge.mjs");
    struct file_error io;
    if (!directory_make(world, &io))
        return io_error(error, world, io);
    if (!file_copy(path_join(root, bridge), path_join(stage, TEXT("world-bridge.mjs")), &io))
        return io_error(error, bridge, io);
    TRY(write_bytes(path_join(world, TEXT("fixture.wasm")), fixture(plant, development), error));
    if (plant) {
        if (development)
            TRY(write_bytes(path_join(world, TEXT("looks")), looks(), error));
        TRY(write_bytes(path_join(world, TEXT("mixer.wasm")), mixer(), error));
        TRY(assets(path_join(world, TEXT("assets")), error));
    }
    struct json modules = json_object(), request = web_game_schema(plant);
    TRY(sources(plant, development, root, &modules, error));
    TRY(write_bytes(path_join(world, TEXT("names.json")), json_print(json_member(&request, TEXT("names"))), error));
    json_set(&request, TEXT("page"), json_text(page));
    json_set(&request, TEXT("app"), json_text(app));
    json_set(&request, TEXT("stage"), json_text(stage));
    json_set(&request, TEXT("development"), json_bool(development));
    json_set(&request, TEXT("sources"), modules);
    json_set(&request, TEXT("compiler"), json_text(TEXT(__VERSION__)));
    json_set(&request, TEXT("optimizer"), json_text(TEXT("clang -Oz, wasm-ld --strip-all")));
    struct process command = {
        .words = LIST_OF(struct slice_list, bun, TEXT("--no-install"), TEXT("--preserve-symlinks"),
                         TEXT("-e"), slice_of(bundle)),
        .directory = root, .input = {true, json_print(request)}, .output = PROCESS_DISCARDED,
        .errors = PROCESS_CAPTURED,
    };
    struct process_result result;
    if (!process_run(&command, &result, &io))
        return io_error(error, bun, io);
    if (result.code)
        return refuse(error, format("Cannot bundle {}: {}", page, slice_trim(result.errors)));
    return true;
}

static bool collect(struct slice_slice_map *files, struct slice stage, struct slice dir, struct slice *error) {
    struct file_error io;
    struct directory_entry_list entries;
    if (!directory_entries(path_join(stage, dir), &entries, &io))
        return io_error(error, dir, io);
    EACH (entry, entries) {
        struct slice name = dir.length ? format("{}/{}", dir, entry->name) : entry->name;
        if (entry->kind == FILE_DIRECTORY) {
            TRY(collect(files, stage, name, error));
            continue;
        }
        if (entry->kind != FILE_REGULAR || (!slice_is(name, "index.html") && slice_slice_map_has(*files, name)))
            return refuse(error, format("Game output conflicts with {}", name));
        struct u8_list bytes;
        if (!file_read(entry->path, &bytes, &io))
            return io_error(error, name, io);
        slice_slice_map_put(files, name, text_of_bytes(bytes));
    }
    return true;
}

// Keep the combined build distinct from a HUD-only site. As for motion.wasm,
// the NUL-prefixed input cannot collide with any app file.
static void record_world(struct web_recording *record, struct slice_slice_map files) {
    struct sha256 hash = sha256_start();
    EACH (file, files) {
        if (!slice_starts(file->key, TEXT("world/")) && !slice_in(file->key, "world-bridge.mjs", "world-boot.mjs"))
            continue;
        sha256_add(&hash, file->key);
        sha256_add(&hash, TEXT("\0"));
        struct u8_x32 content = sha256(file->value);
        sha256_add(&hash, (struct slice){(const char *)content.at, sizeof content.at});
    }
    struct u8_x32 *digest = BOX(sha256_finish(&hash));
    slice_slice_map_put(&record->inputs, TEXT("\0site-game"), (struct slice){(const char *)digest->at, sizeof digest->at});
}

bool web_game(struct web_projection *context, struct slice *error) {
    struct json games = json_member(&context->manifest->json, TEXT("worlds"));
    if (!context->directory.length || games.kind != JSON_OBJECT || games.object.count != 1)
        return refuse(error, TEXT("site-game needs one game in app.json worlds"));
    struct json package = games.object.at[0].value;
    if (package.kind != JSON_STRING || !slice_in(package.string, "exact-game-plant-life", "exact-game-vector-swarm"))
        return refuse(error, TEXT("site-game supports Plant Life and Vector Swarm"));
    bool plant = slice_is(package.string, "exact-game-plant-life");
    bool development = context->recording && context->recording->development;
    if (!fixture(plant, development).length || (plant && !mixer().length))
        return refuse(error, format("Build the compiler with the {} WebAssembly modules for {}",
                                     development ? TEXT("development") : TEXT("release"), package.string));
    if (plant && development && !looks().length)
        return refuse(error, TEXT("Build the compiler with the Plant Life looks data"));
    struct slice_slice_map *files = &context->assets.files;
    EACH (file, *files)
        if (slice_starts(file->key, TEXT("world/")) || slice_in(file->key, "world", "world-bridge.mjs", "world-boot.mjs"))
            return refuse(error, format("Game output conflicts with {}", file->key));
    const struct slice *index = slice_slice_map_get(*files, TEXT("index.html"));
    if (!index)
        return refuse(error, TEXT("site-game needs an index.html page"));
    struct slice html = *index;
    struct slice boot = TEXT("<script type=\"module\" src=\"./world-boot.mjs\"></script>");
    if (!slice_contains(html, boot)) {
        uint32_t at = slice_rfind(html, TEXT("</body>"));
        if (at == NONE)
            return refuse(error, TEXT("Missing body in game page"));
        html = format("{}{}{}", slice_to(html, at), boot, slice_from(html, at));
    }
    struct slice app, stage;
    struct file_error io;
    if (!path_canonical(context->directory, &app, &io))
        return io_error(error, context->directory, io);
    if (!temporary_directory_new((struct temporary_options){.prefix = TEXT("exact-game-")}, &stage, &io))
        return io_error(error, TEXT("Game workspace"), io);
    bool ok = write_bytes(path_join(stage, TEXT("index.html")), html, error)
              && compile_world(app, stage, plant, development, error)
              && collect(files, stage, TEXT(""), error);
    directory_remove_all(stage, nullptr);
    if (ok) {
        if (context->recording)
            record_world(context->recording, *files);
        slice_set_add(&context->wasm_documents, TEXT("index.html"));
        context->local_workers = true;
    }
    return ok;
}

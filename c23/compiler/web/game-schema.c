// game/web/src/schema/page.rs and the Contract HUD pages' examples/schema.rs
#include "game.h"
#include "../surface/plant-life/effects.h"
#include "../surface/vector-swarm/sim.h"
#include <inttypes.h>
#include <stdio.h>

// The web wire uses positional fields for tuple variants. A field's name remains
// in the schema even when it occupies the sole position of a variant.
static const char input[] =
    "{record:[['at','U64'],['player','U8'],['kind',{variants:["
    "[0,'Pressed',[['0','Str']]],"
    "[1,'Released',[['0','Str']]],"
    "[2,'Axis',[['0','Str'],['1',{array:[2,'F32']}]]],"
    "[3,'Pointer',[['0',{record:[['position',{array:[2,'I32']}],['view_size',{array:[2,'U32']}],"
    "['view','U32'],['phase',{variants:[[0,'Down',[]],[1,'Move',[]],[2,'Up',[]],[3,'Cancel',[]]]}],"
    "['ray',{option:{record:[['origin',{array:[3,'I32']}],['direction',{array:[3,'I32']}]]}}]]}]]],"
    "[4,'Arguments',[['0',{seq:'U8'}]]],"
    "[5,'Message',[['0',{record:[['topic','Str'],['payload',{seq:'U8'}]]}]]],"
    "[6,'Content',[['resource','U64'],['digest','U64']]]]}]]}";

static struct slice type_name(struct json *names, struct game_text name) {
    char id[19];
    snprintf(id, sizeof id, "0x%016" PRIx64, plant_sound_id(name));
    struct slice key = slice_copy(slice_of(id));
    json_set(names, key, json_text((struct slice){name.at, name.length}));
    return key;
}

static struct json variants(struct json *names, const char *type, struct slice_list rows) {
    struct slice key = type_name(names, (struct game_text){type, slice_of(type).length});
    struct json_list variants = {};
    for (uint32_t i = 0; i < rows.count; i++) {
        struct json name = json_text(rows.at[i]);
        json_set(names, format("{}/{}", key, i), name);
        PUSH(&variants, JSON_LIST(json_u64(i), name, json_array((struct json_list){})));
    }
    return OBJECT({TEXT("variants"), json_array(variants)});
}

static struct slice plant_args(struct json *names) {
    struct json placement = variants(names, "Placement",
                                     LIST_OF(struct slice_list, TEXT("World"), TEXT("Child")));
    struct json seeded = variants(names, "Seeded", LIST_OF(struct slice_list,
        TEXT("None"), TEXT("AwayByWorldTick"), TEXT("AwayDropsEvents"), TEXT("StrideNotSaved"),
        TEXT("WaterTwice"), TEXT("FeedRerolls"), TEXT("ObsoleteGrows"), TEXT("SellAllOnUnreadable"),
        TEXT("PublishEveryRow"), TEXT("VisitEveryPlant"), TEXT("StandInsOff"), TEXT("CropStandInOff")));
    struct json fields = JSON_LIST(JSON_LIST(json_text(TEXT("paused")), json_text(TEXT("Bool"))),
                                   JSON_LIST(json_text(TEXT("placement")), placement),
                                   JSON_LIST(json_text(TEXT("seeded")), seeded));
    return json_print(OBJECT({TEXT("record"), fields}));
}

static struct json sound_names(void) {
    struct json names = json_object();
    type_name(&names, GAME_TEXT("master"));
    type_name(&names, GAME_TEXT("effects"));
    for (uint32_t i = 0; i < EFFECT_COUNT; i++)
        type_name(&names, bank[i].name);
    return names;
}

// Registration includes look names but only traverses fields of saved columns
// and resources. Neither of these pages registers the generic PagedMap shape.
static void registration(struct json *names, bool plant) {
    static const char core[] =
        "exact-game-core::exact_game_core::pose Transform exact.links WorldPose WorldMatrix InHierarchy "
        "Entity Pose Quat Vec3";
    static const char swarm[] =
        "exact-game-vector-swarm::exact_game_vector_swarm::sim Drone BackdropMarker ArenaState "
        "exact-game-2d::exact_game_2d Sprite Shape Number Text";
    static const char garden[] =
        "exact-game-plant-life::exact_game_plant_life Plant Fruit Bagged Gardener "
        "PlantLook FruitLook BagRow GardenerLook PlotHud Status Timers ShopRow Clock "
        "Rules GardenClock Schedule Farm Plots Shop Weather Census Due plant-life.queue-entry plant-life.tile-entry "
        "exact-game-plant-life::exact_game_plant_life::drawn Shown ViewStyle GardenLight "
        "exact-game-plant-life::exact_game_plant_life::contract_hud "
        "exact-game-core::exact_game_core::publish Published "
        "exact-game-render-core::exact_game_render_core::looks Place "
        "exact-game-3d::exact_game_3d Solid Sun Fill Environment ModelLook "
        "exact-game-3d::exact_game_3d::effects Atmosphere "
        "exact-game-3d::exact_game_3d::lamps Lamp Spot "
        "exact-game-3d::exact_game_3d::particles Emitter3D "
        "exact-game-post::exact_game_post::ao AmbientOcclusion "
        "exact-game-post::exact_game_post::bloom Bloom "
        "exact-game-post::exact_game_post::builtins::grade_component Grade "
        "exact-game-post::exact_game_post::builtins::outline_component Outline "
        "exact-game-post::exact_game_post::builtins::tone_map_component ToneMap "
        "exact-game-audio::exact_game_audio Voice Listener";
    struct slice list = format("{} {}", slice_of(core), slice_of(plant ? garden : swarm));
    EACH (name, slice_split(list, TEXT(" ")))
        type_name(names, (struct game_text){name->at, name->length});
    if (plant) {
        variants(names, "Gesture", LIST_OF(struct slice_list, TEXT("None"), TEXT("Plant"),
            TEXT("Water"), TEXT("Harvest"), TEXT("Feed"), TEXT("Refill")));
        variants(names, "Sky", LIST_OF(struct slice_list, TEXT("Clear"), TEXT("Rain"), TEXT("Snow"), TEXT("Storm")));
        variants(names, "Event", LIST_OF(struct slice_list, TEXT("Grow"), TEXT("Ripen"),
            TEXT("Restock"), TEXT("Weather")));
    }
}

struct json web_game_schema(bool plant) {
    struct json names = json_object();
    registration(&names, plant);
    static const struct game_text common[] = {
        GAME_TEXT("InputEvent"), GAME_TEXT("Args"), GAME_TEXT("Pointer"), GAME_TEXT("Ray"),
        GAME_TEXT("Inbound"),
    };
    for (uint32_t i = 0; i < sizeof common / sizeof *common; i++)
        type_name(&names, common[i]);
    variants(&names, "InputKind", LIST_OF(struct slice_list, TEXT("Pressed"), TEXT("Released"),
        TEXT("Axis"), TEXT("Pointer"), TEXT("Arguments"), TEXT("Message"), TEXT("Content")));
    variants(&names, "PointerPhase", LIST_OF(struct slice_list, TEXT("Down"), TEXT("Move"),
        TEXT("Up"), TEXT("Cancel")));
    struct slice command = plant ? TEXT("plant-life.say") : TEXT("vector-swarm.say");
    struct json publication = OBJECT({TEXT("str"), json_u64(plant ? 65000 : 4096)});
    struct json publications = OBJECT({TEXT("hud_json"), publication});
    struct json message = OBJECT({TEXT("str"), json_u64(4096)});
    struct json messages = OBJECT({command, message});
    if (plant)
        json_set(&messages, TEXT("plant-life.away"), json_text(TEXT("U64")));

    struct builder out = {};
    put_format(&out, "export const publications = {};\n", json_print(publications));
    put_format(&out, "export const messagesIn = {};\n", json_print(messages));
    put(&out, TEXT("export const messagesOut = {};\n"
                   "export const bridgeWire = {seq:{record:[['kind','U8'],['name','Str'],['payload',{seq:'U8'}]]}};\n"));
    put(&out, plant ? TEXT("export const actions = ['act','water','refill','feed','jump','north','south',"
                            "'east','west','overview','smooth','look','closeup'];\n")
                    : TEXT("export const actions = [];\n"));
    put_format(&out, "export const input = {};\n", slice_of(input));
    struct slice args = plant ? plant_args(&names) : TEXT("{record:[['initial_drones','U32']]}");
    put_format(&out, "export const argumentsShape = {};\n", args);
    put_format(&out, "export const tickRate = {};\n", plant ? PLANT_HZ : VECTOR_SWARM_HZ);
    put_format(&out, "export const seed = {}n;\n", plant ? PLANT_SEED : VECTOR_SWARM_SEED);
    return OBJECT({TEXT("schema"), json_text(built(&out))}, {TEXT("names"), names},
                  {TEXT("messagesIn"), messages}, {TEXT("publications"), publications},
                  {TEXT("sounds"), plant ? sound_names() : json_null()});
}

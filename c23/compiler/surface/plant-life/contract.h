#ifndef EXACT_PLANT_LIFE_CONTRACT_H
#define EXACT_PLANT_LIFE_CONTRACT_H
#include "plant-life.h"

#define PLANT_SAY_TOPIC GAME_TEXT("plant-life.say")
#define PLANT_SAY_REFUSED_TOPIC GAME_TEXT("plant-life.say_refused")
#define PLANT_HUD_JSON_NAME GAME_TEXT("hud_json")
enum { PLANT_HUD_JSON_MAX_BYTES = 65000, PLANT_BAG_PAGE_SIZE = 7 };

enum plant_say_kind : uint8_t {
    PLANT_SAY_ACT, PLANT_SAY_WATER, PLANT_SAY_REFILL, PLANT_SAY_FEED, PLANT_SAY_JUMP,
    PLANT_SAY_BUY, PLANT_SAY_HOLD, PLANT_SAY_SELL, PLANT_SAY_SELL_ALL, PLANT_SAY_COMPOST,
    PLANT_SAY_DELIVER, PLANT_SAY_HARVEST_ALL, PLANT_SAY_EXPAND, PLANT_SAY_AWAY_SECONDS,
    PLANT_SAY_PAGE, PLANT_SAY_LOOK, PLANT_SAY_LOOK_NEXT, PLANT_SAY_CLOSEUP, PLANT_SAY_OVERVIEW,
    PLANT_SAY_SMOOTH,
};

struct plant_say {
    uint8_t origin;
    enum plant_say_kind kind;
    uint64_t value;
};

bool plant_parse_say(struct game_text text, struct plant_say *out);
struct game_text plant_look_name(uint8_t look);
#endif

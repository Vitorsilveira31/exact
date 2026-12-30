// game/fixtures/chronobounce/src/lib.rs
#include "chronobounce.h"
#include "../game-math.h"
#include "../game-json.h"

size_t chronobounce_hud_json(const struct chronobounce *world, struct game_text note, char *out, size_t capacity) {
    const struct chrono_score *score = &world->score;
    uint32_t remaining = 0;
    for (unsigned i = 0; i < CHRONOBOUNCE_CHIMES; ++i)
        remaining += !world->chimes[i].hit;
    int32_t degrees = (int32_t)game_round(world->aim.angle_rad * 57.29578f);
    struct game_json json = {.bytes = out, .capacity = capacity};
    game_json_literal(&json, "{\"score\":");
    game_json_number(&json, score->points);
    game_json_literal(&json, ",\"combo\":");
    game_json_number(&json, score->combo);
    game_json_literal(&json, ",\"bestStreak\":");
    game_json_number(&json, score->best_streak);
    game_json_literal(&json, ",\"shotsLeft\":");
    game_json_number(&json, score->shots_left);
    game_json_literal(&json, ",\"chimesRemaining\":");
    game_json_number(&json, remaining);
    game_json_literal(&json, ",\"aimDeg\":");
    if (degrees < 0)
        game_json_byte(&json, '-');
    game_json_number(&json, degrees < 0 ? -degrees : degrees);
    game_json_literal(&json, ",\"shardsCarried\":");
    game_json_number(&json, score->shards_carried);
    game_json_literal(&json, ",\"inFlight\":");
    game_json_literal(&json, world->orb.active ? "true" : "false");
    game_json_literal(&json, ",\"won\":");
    game_json_literal(&json, remaining == 0 ? "true" : "false");
    game_json_literal(&json, ",\"note\":");
    game_json_quoted(&json, note);
    game_json_byte(&json, '}');
    return game_json_finish(&json);
}

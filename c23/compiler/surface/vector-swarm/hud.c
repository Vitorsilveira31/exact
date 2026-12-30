// game/fixtures/vector-swarm/src/lib.rs
#include "sim.h"
#include "../game-json.h"

size_t vector_swarm_hud_json(const struct vector_swarm *sim, const struct vector_swarm_telemetry *telemetry,
                             char *out, size_t capacity) {
    static const struct vector_swarm_telemetry defaults = {.glyph_backend = GAME_TEXT("Fallback")};
    if (!telemetry)
        telemetry = &defaults;
    const struct vector_swarm_arena *arena = &sim->arena;
    struct game_json json = {.bytes = out, .capacity = capacity};
    game_json_literal(&json, "{\"wave\":");
    game_json_number(&json, arena->wave);
    game_json_literal(&json, ",\"score\":");
    game_json_number(&json, arena->score);
    game_json_literal(&json, ",\"combo\":");
    game_json_number(&json, arena->combo);
    game_json_literal(&json, ",\"destroyed\":");
    game_json_number(&json, arena->destroyed);
    game_json_literal(&json, ",\"alive\":");
    game_json_number(&json, vector_swarm_alive(sim));
    game_json_literal(&json, ",\"blur\":");
    game_json_literal(&json, arena->blur_enabled ? "true" : "false");
    game_json_literal(&json, ",\"indirect\":");
    game_json_literal(&json, telemetry->indirect_active ? "true" : "false");
    game_json_literal(&json, ",\"painterReady\":");
    game_json_literal(&json, telemetry->painter_ready ? "true" : "false");
    game_json_literal(&json, ",\"painterKib\":");
    game_json_number(&json, telemetry->painter_charged_kib);
    game_json_literal(&json, ",\"frames\":");
    game_json_number(&json, telemetry->frames_encoded);
    game_json_literal(&json, ",\"mode\":");
    game_json_literal(&json, telemetry->indirect_active ? "\"DrawIndexedIndirect\"" : "\"DrawIndexed\"");
    game_json_literal(&json, ",\"glyphBackend\":");
    game_json_quoted(&json, telemetry->glyph_backend);
    game_json_byte(&json, '}');
    return game_json_finish(&json);
}

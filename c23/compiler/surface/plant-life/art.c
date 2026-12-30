// game/fixtures/plant-life/src/art.rs and game/asset/src/arrival.rs
#include "paths.h"
#include "../assets/mips.h"

static uint64_t handle(const char *name) {
    size_t n = 0;
    while (name[n])
        ++n;
    return game_asset_hash((const uint8_t *)name, n);
}

static bool valid_mips(const struct game_asset_family *family, const struct game_asset_entry *e) {
    const struct game_asset_record *record = game_asset_record(family, e->digest);
    if (!record || record->len < 16 || record->len != e->bytes)
        return false;
    const uint8_t *b = record->bytes;
    if (b[0] != 'E' || b[1] != 'X' || b[2] != 'A' || b[3] != 'R' || b[4] != GAME_ASSET_MODEL_PICTURE
        || (b[5] != 1 && b[5] != 2) || b[6] > 2 || b[7] > 1 || b[8] > GAME_ASSET_BC7)
        return false;
    for (unsigned i = b[5] == 1 ? 8 : 9; i < 16; ++i)
        if (b[i])
            return false;
    uint32_t side = 256u << b[6];
    if (e->border != b[7] || e->keepers != b[8] || e->size[0] != side || e->size[1] != side
        || e->cells[0] != 9u + b[6] || e->cells[1] != 1)
        return false;
    return 16 + game_mip_length((enum game_asset_encoding)b[8], side) == record->len;
}

static const struct game_asset_entry *picture(const struct game_asset_family *family,
                                               const struct game_model *model, uint32_t index) {
    uint64_t key;
    if (!game_model_picture(model, index, &key))
        return nullptr;
    const struct game_asset_entry *entry = game_asset_find(family, key);
    return entry && entry->kind == GAME_ASSET_MODEL_PICTURE ? entry : nullptr;
}

static const char *load_model(const struct game_asset_family *family, const struct game_asset_entry *entry,
                              struct game_model *model) {
    const struct game_asset_record *record = game_asset_record(family, entry->digest);
    if (!record || record->len != entry->bytes)
        return "Plant Life model record missing or truncated.";
    const char *why = game_model_decode(record->bytes, record->len, model);
    if (why)
        return why;
    if (model->counts[0] != entry->size[0] || model->counts[1] != entry->size[1]
        || model->counts[2] != entry->cells[0] || model->counts[3] != entry->cells[1])
        return "Plant Life model dimensions differ from its catalogue.";
    for (uint32_t i = 0; i < model->counts[5]; ++i)
        if (!picture(family, model, i))
            return "Plant Life model picture absent from its catalogue.";
    for (uint32_t i = 0; i < model->counts[3]; ++i) {
        struct game_model_material material;
        if (!game_model_material(model, i, &material))
            return "Plant Life material index outside its model.";
        for (uint32_t slot = 0; slot < 5; ++slot) {
            uint32_t index = material.pictures[slot][0];
            if (index == GAME_MODEL_NONE)
                continue;
            const struct game_asset_entry *p = picture(family, model, index);
            if (!p || p->border != (slot == 0 || slot == 3))
                return "Plant Life material and picture disagree on the colour space.";
        }
    }
    return nullptr;
}

const char *plant_art_order(const struct game_asset_family *family, const uint64_t groups[PLANT_KINDS + 1],
                            uint32_t order[PLANT_MODEL_COUNT - 1]) {
    const struct game_asset_entry *models[PLANT_MODEL_COUNT] = {};
    for (size_t i = 0; i < PLANT_MODEL_COUNT - 1; ++i) {
        size_t index = 1 + (PLANT_MODEL_CROPS - 1 + i) % (PLANT_MODEL_COUNT - 1);
        const struct game_asset_entry *e = game_asset_find(family, handle(paths[index]));
        if (!e || e->kind != GAME_ASSET_MODEL)
            return paths[index];
        models[index] = e;
    }
    size_t n = 0;
    // The opening garden arrives first, then each crop in declaration order.
    for (size_t group = 0; group <= PLANT_KINDS; ++group) {
        size_t start = n;
        for (uint32_t i = 1; i < PLANT_MODEL_COUNT; ++i) {
            if (models[i]->group != groups[group])
                continue;
            size_t at = n++;
            while (at > start && models[order[at - 1]]->handle > models[i]->handle) {
                order[at] = order[at - 1];
                --at;
            }
            order[at] = i;
        }
    }
    if (n != PLANT_MODEL_COUNT - 1)
        return "Plant Life model is outside the requested asset groups.";
    return nullptr;
}

const char *plant_art_groups(uint64_t groups[PLANT_KINDS + 1]) {
    // The mature orchard trees belong to start even though their young stages arrive by crop.
    groups[0] = handle("start");
    for (uint32_t i = 0; i < PLANT_KINDS; ++i) {
        struct game_text id = PLANT_CROPS[i].id;
        uint8_t group[32] = "crop-";
        if (id.length > sizeof group - 5)
            return "Plant Life crop group name too long.";
        for (uint32_t j = 0; j < id.length; ++j)
            group[5 + j] = (uint8_t)id.at[j];
        groups[i + 1] = game_asset_hash(group, 5 + id.length);
    }
    return nullptr;
}

const char *plant_art_load(const struct game_asset_family *family, struct plant_art *out) {
    if (!family || !out)
        return "Missing Plant Life asset catalogue.";
    for (size_t i = 0; i < family->count; ++i) {
        const struct game_asset_entry *e = &family->entries[i];
        if (e->kind == GAME_ASSET_MODEL_PICTURE && !valid_mips(family, e))
            return "Invalid Plant Life model mip chain.";
    }
    uint64_t groups[PLANT_KINDS + 1];
    const char *error = plant_art_groups(groups);
    if (error)
        return error;
    for (uint32_t i = 1; i < PLANT_MODEL_COUNT; ++i) {
        const struct game_asset_entry *e = game_asset_find(family, handle(paths[i]));
        if (!e || e->kind != GAME_ASSET_MODEL)
            return paths[i];
        bool arrives = false;
        for (uint32_t j = 0; j <= PLANT_KINDS; ++j)
            arrives |= e->group == groups[j];
        if (!arrives)
            return "Plant Life model is outside the requested asset groups.";
        const char *why = load_model(family, e, &out->models[i]);
        if (why)
            return why;
        out->entries[i] = e;
    }
    return nullptr;
}

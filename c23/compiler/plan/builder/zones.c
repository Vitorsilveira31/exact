// plan/src/builder/zones.rs
#include "../plan.h"

// The rules of a `time_zones` row by their bytes, as a sorted map.
MAP(rule_bytes_map, struct u8_list, struct bytes, u8_list_order);

// Sets `index` to the row of `name`, or to where it would be inserted; true when the row exists.
static bool time_zone_search(const struct plan *plan, struct slice name, uint32_t *index) {
    uint32_t low = 0, high = plan->time_zones.count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        int order = slice_compare(plan_str(plan, plan->time_zones.at[middle].name), name);
        if (order == 0) {
            *index = middle;
            return true;
        }
        if (order < 0)
            low = middle + 1;
        else
            high = middle;
    }
    *index = low;
    return false;
}

// zones.rs:5-32
void plan_builder_time_zones(struct plan_builder *self, struct slice_u8_list_pair_list zones) {
    struct rule_bytes_map rules = {};
    EACH (row, self->plan.time_zones)
        rule_bytes_map_put(&rules, plan_bytes(&self->plan, row->rules), row->rules);
    EACH (zone, zones) {
        struct slice name = slice_ascii_lower(zone->first);
        uint32_t index;
        if (time_zone_search(&self->plan, name, &index))
            continue;
        struct str_id name_id = plan_builder_str(self, name);
        bool fresh;
        struct bytes *place = rule_bytes_map_entry(&rules, zone->second, &fresh);
        if (fresh) {
            *place = (struct bytes){.offset = self->plan.data.count, .len = zone->second.count};
            EXTEND(&self->plan.data, zone->second);
        }
        INSERT(&self->plan.time_zones, index, (struct time_zones_row){.name = name_id, .rules = *place});
    }
}

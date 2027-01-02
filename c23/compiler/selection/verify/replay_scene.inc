// The independent replay wire projection. Keep strings backed by the revision's UTF-8
// buffer only until the answer is printed; the session arena owns the JSON containers.
#include "replay_scene_visual.inc"
#include "replay_scene_input.inc"
#include "replay_scene_extra.inc"

static struct json replay_scene_header(const struct scene_header *header) {
    return OBJECT({TEXT("session"), json_u64(header->session)},
                  {TEXT("revision"), json_u64(header->revision)},
                  {TEXT("base"), json_u64(header->base)},
                  {TEXT("tables"), json_u64(header->tables)},
                  {TEXT("schema"), json_u64(header->schema)},
                  {TEXT("generation"), json_u64(header->generation)},
                  {TEXT("whole"), json_u64(header->whole)},
                  {TEXT("roots"), json_u64(header->roots)});
}

static struct json replay_scene_revision(const struct scene_revision *revision) {
    struct json_list nodes = {};
    EACH (row, revision->nodes) {
        PUSH(&nodes, OBJECT({TEXT("node"), json_u64(row->node)},
                            {TEXT("generation"), json_u64(row->generation)},
                            {TEXT("kind"), json_u64(row->kind)},
                            {TEXT("flags"), json_u64(row->flags)},
                            {TEXT("x"), json_f64(row->x)},
                            {TEXT("y"), json_f64(row->y)},
                            {TEXT("width"), json_f64(row->width)},
                            {TEXT("height"), json_f64(row->height)},
                            {TEXT("children_offset"), json_u64(row->children_offset)},
                            {TEXT("children_count"), json_u64(row->children_count)}));
    }

    struct json_list texts = {};
    EACH (row, revision->texts) {
        struct json value = OBJECT({TEXT("node"), json_u64(row->node)},
                                   {TEXT("text_offset"), json_u64(row->text_offset)},
                                   {TEXT("text_count"), json_u64(row->text_count)});
#if EXACT_NATIVE
        json_set(&value, TEXT("selectable"), json_u64(row->selectable));
#endif
        PUSH(&texts, value);
    }
    struct json_list labels = {};
    EACH (row, revision->labels)
        PUSH(&labels, OBJECT({TEXT("node"), json_u64(row->node)},
                             {TEXT("label_offset"), json_u64(row->label_offset)},
                             {TEXT("label_count"), json_u64(row->label_count)}));

    struct json_list roles = {};
    EACH (row, revision->roles)
        PUSH(&roles, OBJECT({TEXT("node"), json_u64(row->node)},
                            {TEXT("role"), json_u64(row->role)},
                            {TEXT("state"), json_u64(row->state)},
                            {TEXT("value"), json_u64(row->value)}));

    struct json_list entries = {};
    EACH (row, revision->entries) {
        struct json entry = OBJECT({TEXT("visit"), json_u64(row->visit)},
                                   {TEXT("node"), json_u64(row->node)},
                                   {TEXT("outlet"), json_u64(row->outlet)},
                                   {TEXT("order"), json_u64(row->order)},
                                   {TEXT("presentation"), json_u64(row->presentation)},
                                   {TEXT("url_offset"), json_u64(row->url_offset)},
                                   {TEXT("url_count"), json_u64(row->url_count)},
                                   {TEXT("route"), json_u64(row->route)},
                                   {TEXT("modal_group"), json_u64(row->modal_group)},
                                   {TEXT("column"), json_u64(row->column)},
                                   {TEXT("presented_stack"), json_u64(row->presented_stack)});
#if EXACT_NATIVE
        json_set(&entry, TEXT("back_withheld"), json_u64(row->back_withheld));
#endif
        PUSH(&entries, entry);
    }

    struct json_list children = {};
    EACH (child, revision->children)
        PUSH(&children, json_u64(*child));
    struct json_list removals = {};
    EACH (row, revision->removals)
        PUSH(&removals, OBJECT({TEXT("key"), json_u64(row->key)},
                               {TEXT("table"), json_u64(row->table)}));
    struct json_list utf8 = {};
    EACH (byte, revision->utf8)
        PUSH(&utf8, json_u64(*byte));
    struct json_list replaces = {};
    EACH (row, revision->replaces)
        PUSH(&replaces, OBJECT({TEXT("node"), json_u64(row->node)},
                               {TEXT("from"), json_u64(row->from)}));

    struct json result =
        OBJECT({TEXT("header"), replay_scene_header(&revision->header)},
               {TEXT("nodes"), json_array(nodes)},
               {TEXT("texts"), json_array(texts)},
               {TEXT("labels"), json_array(labels)},
               {TEXT("roles"), json_array(roles)},
               {TEXT("entries"), json_array(entries)},
               {TEXT("children"), json_array(children)},
               {TEXT("removals"), json_array(removals)},
               {TEXT("utf8"), json_array(utf8)});
    if (revision->replaces.count)
        json_set(&result, TEXT("replaces"), json_array(replaces));
#if EXACT_NATIVE
    if (revision->positions.count) {
        struct json_list positions = {};
        EACH (row, revision->positions)
            PUSH(&positions, OBJECT({TEXT("node"), json_u64(row->node)},
                                    {TEXT("tx"), json_f64(row->tx)},
                                    {TEXT("ty"), json_f64(row->ty)}));
        json_set(&result, TEXT("positions"), json_array(positions));
    }
#endif
    verify_scene_visual_json(&result, revision);
    verify_scene_input_json(&result, revision);
    verify_scene_extra_json(&result, revision);
    return result;
}

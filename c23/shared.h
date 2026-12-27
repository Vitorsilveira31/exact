#ifdef EX_SHARED
// Data from apps/shared-elements/data/src/lib.rs. The first twelve
// records have their own list links because both projections coexist.
typedef struct {
    Json item, cells[5];
    char id[8], title[48];
} AlbumItem;
static AlbumItem grid[12], album[200], notes[3], jobs[5];
static Json selections[4];
static void album_init(void) {
    static const char *const files[] = {"assets/north-shore.jpg",  "assets/ochre-dunes.jpg",
                                        "assets/alpine-water.jpg", "assets/winter-ridge.jpg",
                                        "assets/glasshouse.jpg",   "assets/last-light.jpg"};
    static const char *const places[] = {"North Shore",  "Ochre Dunes", "Alpine Water",
                                         "Winter Ridge", "Glasshouse",  "Last Light"};
    static const char *const tones[] = {"#2f5d62", "#b0703c", "#3d6b8c",
                                        "#7b8794", "#4f6f52", "#8c4a3d"};
    static const char *const titles[] = {"Morning", "Afternoon", "Evening"};
    static const char *const messages[] = {
        "Coffee, then the long walk along the shore while the light is still low.",
        "The glasshouse in the heat of the day, and a nap in the shade after.",
        "Last light over the ridge; dinner when the stars come out."};
    static const char *const colors[] = {"light-dark(#e8d5b7, #403326)", "light-dark(#cfe3d4, #263d30)",
                                         "light-dark(#d6d3ec, #343047)"};
    static const char *const labels[] = {"Pack the camera", "Charge batteries", "Print the map",
                                         "Book the ferry", "Water the plants"};
    AlbumItem *groups[] = {grid, album, notes, jobs};
    int sizes[] = {12, 200, 3, 5};
    for (int k = 0; k < 4; ++k) {
        selections[k] = (Json){.kind = J_ARRAY, .count = sizes[k], .first = &groups[k]->item};
        for (int j = 0; j < sizes[k]; ++j) {
            AlbumItem *a = &groups[k][j];
            a->id[0] = "ppct"[k];
            integer_text(a->id + 1, j + 1);
            Json *v = a->cells;
            v[0] = (Json){.kind = J_STRING, .key = "id", .text = a->id};
            if (k < 2) {
                int i = j % 6;
                int n = append_text(a->title, sizeof a->title, 0, places[i]);
                a->title[n++] = ' ';
                integer_text(a->title + n, j / 6 + 1);
                v[1] = (Json){.kind = J_NUMBER, .key = "n", .number = j + 1};
                v[2] = (Json){.kind = J_STRING, .key = "asset", .text = files[i]};
                v[3] = (Json){.kind = J_STRING, .key = "title", .text = a->title};
                v[4] = (Json){.kind = J_STRING, .key = "tone", .text = tones[i]};
            } else if (k == 2) {
                v[1] = (Json){.kind = J_STRING, .key = "title", .text = titles[j]};
                v[2] = (Json){.kind = J_STRING, .key = "body", .text = messages[j]};
                v[3] = (Json){.kind = J_STRING, .key = "color", .text = colors[j]};
            } else {
                v[1] = (Json){.kind = J_NUMBER, .key = "bit", .number = 1 << j};
                v[2] = (Json){.kind = J_STRING, .key = "label", .text = labels[j]};
            }
            a->item = provider_object(v, k < 2 ? 5 : k == 2 ? 4 : 3);
            if (j) groups[k][j - 1].item.next = &a->item;
        }
    }
}
#endif

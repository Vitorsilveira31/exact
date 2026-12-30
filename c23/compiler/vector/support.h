// Copies, equality and order of the types of vector.h, which includes this.
struct lower_value lower_value_clone(struct lower_value x);
bool lower_value_equal(struct lower_value a, struct lower_value b);
int lower_value_compare(struct lower_value a, struct lower_value b);
struct record_seg_list record_seg_list_clone(struct record_seg_list x);
bool record_seg_list_equal(struct record_seg_list a, struct record_seg_list b);
int record_seg_list_compare(struct record_seg_list a, struct record_seg_list b);
struct record_geometry record_geometry_clone(const struct record_geometry *x);
bool record_geometry_equal(const struct record_geometry *a, const struct record_geometry *b);
int record_geometry_compare(const struct record_geometry *a, const struct record_geometry *b);
struct record_seg record_seg_clone(struct record_seg x);
bool record_seg_equal(struct record_seg a, struct record_seg b);
int record_seg_compare(struct record_seg a, struct record_seg b);
struct record_geometry_option record_geometry_option_clone(struct record_geometry_option x);
bool record_geometry_option_equal(struct record_geometry_option a, struct record_geometry_option b);
int record_geometry_option_compare(struct record_geometry_option a, struct record_geometry_option b);

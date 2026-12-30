// Copies, equality and order of the types of images.h, which includes this.
struct image_size image_size_clone(const struct image_size *x);
bool image_size_equal(const struct image_size *a, const struct image_size *b);
int image_size_compare(const struct image_size *a, const struct image_size *b);
struct image_size_list image_size_list_clone(struct image_size_list x);
bool image_size_list_equal(struct image_size_list a, struct image_size_list b);
int image_size_list_compare(struct image_size_list a, struct image_size_list b);

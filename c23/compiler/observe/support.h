// Copies, equality and order of the types of observe.h, which includes this.
struct observe_observed observe_observed_clone(const struct observe_observed *x);
bool observe_observed_equal(const struct observe_observed *a, const struct observe_observed *b);
int observe_observed_compare(const struct observe_observed *a, const struct observe_observed *b);
struct observe_observed_option observe_observed_option_clone(struct observe_observed_option x);
bool observe_observed_option_equal(struct observe_observed_option a, struct observe_observed_option b);
int observe_observed_option_compare(struct observe_observed_option a, struct observe_observed_option b);
struct observe_reader observe_reader_clone(const struct observe_reader *x);
bool observe_reader_equal(const struct observe_reader *a, const struct observe_reader *b);
int observe_reader_compare(const struct observe_reader *a, const struct observe_reader *b);

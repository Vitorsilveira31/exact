// Copies, equality and order of the types of stdlib.h, which includes this.
struct unicode_form_option unicode_form_option_clone(struct unicode_form_option x);
bool unicode_form_option_equal(struct unicode_form_option a, struct unicode_form_option b);
int unicode_form_option_compare(struct unicode_form_option a, struct unicode_form_option b);

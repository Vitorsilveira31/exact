// layout/api/src/incremental/unfinished.rs
#include "../layout.h"

// unfinished.rs:12-24
struct slice_option layout_job_unfinished(struct layout_job *self) {
    const struct txn_state *txn = &self->state.txn;
    if (txn->ending.some)
        return (struct slice_option){true, txn->ending.value.kind == TXN_END_COMMIT ? TEXT("commit")
                                                                                    : TEXT("rollback")};
    if (txn->removing.some)
        return (struct slice_option){true, TEXT("removal")};
    if (txn->validating)
        return (struct slice_option){true, TEXT("revalidation")};
    if (txn->active)
        return (struct slice_option){true, TEXT("turn")};
    if (self->state.current)
        return (struct slice_option){true, TEXT("layout")};
    if (self->applying || self->writes.count)
        return (struct slice_option){true, TEXT("batch of writes")};
    return (struct slice_option){};
}

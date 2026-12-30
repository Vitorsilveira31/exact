// contract/syntax/src/tool.rs
#include "syntax.h"

// tool.rs:27-33
struct slice consequence_word(enum consequence self) {
    switch (self) {
    case CONSEQUENCE_READS:
        return TEXT("reads");
    case CONSEQUENCE_WRITES:
        return TEXT("writes");
    case CONSEQUENCE_DESTROYS:
        return TEXT("destroys");
    }
    UNREACHABLE("every consequence is matched");
}

// tool.rs:66-68
struct slice tool_derive(struct slice tool, struct slice clause) {
    return format("tool:{}:{}", tool, clause);
}
